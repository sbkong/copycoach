// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/tuning.h"

#include <QColor>
#include <QString>
#include <QWidget>

#include <array>
#include <vector>

class QPainter;

// A small fretboard diagram for the help overlay (user 2026-12-07 "지판을 여러 개로 나눠서 진행을 보여주기"): one
// chord's voicing, cropped to the frets it uses, strings 1 (high e) at top to 6 at bottom. Several in a row show a
// progression. Unlike FretboardView it draws no wood or inlays: a clean chart on the content surface, so the
// shape reads at thumbnail size.
namespace cc::ui
{

class Theme;

struct DiagramDot {
    theory::StringFret position{1, 0};
    QString label; // "R", "3", "7", a note name...
    QColor fill;
};

class ChordDiagram final : public QWidget
{
    Q_OBJECT
public:
    explicit ChordDiagram(const Theme &theme, QWidget *parent = nullptr);

    /// The dots to draw; the fret window is the lowest fretted note minus one (or the open nut) to three frets
    /// past it, always at least minFrets wide.
    void setDots(std::vector<DiagramDot> dots);
    [[nodiscard]] const std::vector<DiagramDot> &dots() const;

    /// The six open-string note names (high e first), drawn in a left gutter so the chart reads as a guitar
    /// neck (user 2026-12-08). Empty leaves the gutter off.
    void setStringNames(std::array<QString, 6> names);
    [[nodiscard]] int firstFret() const;
    [[nodiscard]] int lastFret() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Geometry;
    void computeWindow();
    void paintBoard(QPainter &painter, const Geometry &geom) const;
    [[nodiscard]] bool isPlayed(int string) const;

    const Theme *m_theme;
    std::vector<DiagramDot> m_dots;
    int m_firstFret = 0;
    int m_lastFret = 4;
    std::array<QString, 6> m_stringNames{};
};

} // namespace cc::ui
