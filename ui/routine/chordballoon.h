// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/tuning.h"
#include "ui/routine/slotbuilder.h"

#include <QWidget>

#include <optional>

// The chalk balloon over a chord name in the routine score (user 2026-12-05, request 4: the fingering that sat
// in the session-view mockup's module line shows on mouse-over of the score). Name, roman numeral, root string,
// the upper four, the next chord, and a six-string six-fret window with the voicing's dots in their degree
// colours. Mouse only (design review 10, proposal d); keyboard users have the 전체 진행 view. A child of the
// window, over everything, transparent to the mouse so the pointer keeps moving on the score.
namespace cc::ui
{

class Settings;
class Theme;

class ChordBalloon final : public QWidget
{
    Q_OBJECT
public:
    ChordBalloon(const Theme &theme, const Settings &settings, QWidget *parent);

    /// Shows `slot` with its tail at `anchor` (parent coordinates: the top centre of the chord name).
    void showSlot(const Slot &slot, const Slot *next, const theory::Tuning &tuning, QPoint anchor);

    [[nodiscard]] QString title() const;
    /// "IVmaj7 · 5번줄 · 윗 4음 Am7 · 다음 Bm7♭5" (whatever applies).
    [[nodiscard]] QString detail() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    [[nodiscard]] int firstFret() const;
    void paintBubble(QPainter &painter) const;
    void paintWindow(QPainter &painter, const QRectF &grid) const;
    void paintDots(QPainter &painter, const QRectF &grid) const;
    [[nodiscard]] QRectF gridRect() const;

    const Theme *m_theme;
    const Settings *m_settings;
    Slot m_slot;
    theory::Tuning m_tuning;
    QString m_detail;
    int m_tail = 0; // x of the tail tip, in our coordinates
};

} // namespace cc::ui
