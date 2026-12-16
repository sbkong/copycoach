// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QPointF>
#include <QRectF>
#include <QWidget>

#include <optional>
#include <vector>

class QGridLayout;
class QMouseEvent;
class QToolButton;
class QVariantAnimation;

// The one shape every exclusive choice takes (design review 2026-11-29, Fluent "one shape for interactive
// elements"): flat text buttons, the chosen one circled like a word on a chalkboard (design review 10, user
// 2026-12-05 N 칠판: a marker-colour oval, no fill, no frame; Body Strong). Replaces the three looks the routine
// had (auto-raise pairs, a tab bar, loose inspector rows) and the ink pill of 2026-12-04. One frame = one
// auto-exclusive group, so two frames never uncheck each other. The frame paints the oval itself and slides it
// to a newly checked button like Apple's segmented control (user 2026-12-03 "스르륵"): motion.duration-fast with
// the Windows decelerate curve. The oval can also be dragged (user 2026-12-03): on release it springs to the
// button nearest to where it was let go, so a drag that stops short of the midpoint falls back. No momentum: a
// flick carried it past the segment the user meant (user 2026-12-04).
class QPainter;

namespace cc::ui
{

class Theme;

class SegmentFrame : public QWidget
{
    Q_OBJECT
public:
    explicit SegmentFrame(const Theme &theme, QWidget *parent = nullptr);

    /// Buttons wrap after this many (0 = one row); set before the first addButton.
    void setColumns(int columns);
    /// Half the usual gap between buttons (the key grid, user 2026-12-06).
    void setCompact();
    /// Up to `count` buttons checked at once instead of exactly one (오늘 조정: two keys, two scale modes). The
    /// oldest check gives way to a new one past the limit. Each checked button gets its own oval; no slide,
    /// no drag. Set before the first addButton; 0 = exclusive (the default).
    void setMaxChecked(int count);
    /// The checked buttons, oldest check first (one or none when exclusive).
    [[nodiscard]] std::vector<QToolButton *> checkedButtons() const;
    /// A checkable, auto-exclusive button in the frame; `accessible` names it for tests and screen readers.
    QToolButton *addButton(const QString &text, const QString &accessible);
    /// Keeps the button in Body Strong whether or not it is checked (today's keys, user 2026-12-03).
    void setAlwaysStrong(const QToolButton *button);
    /// Draws the button in the secondary ink (the keys that are not today's, user 2026-12-05 "연하게").
    void setFaded(QToolButton *button);
    [[nodiscard]] const std::vector<QToolButton *> &buttons() const;
    /// Where the selection oval is drawn right now: under the checked button, under the pointer, or on its way.
    /// The rectangle is the button's; the oval painted around it reaches `ovalReach()` past its sides.
    [[nodiscard]] QRectF highlightRect() const;
    [[nodiscard]] int ovalReach() const;

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void reserveBoldWidth(QToolButton *button) const;
    [[nodiscard]] QRectF innerRect() const;
    void slideTo(const QToolButton *button);
    void pressOn(QToolButton *button, const QMouseEvent *event);
    void dragTo(const QMouseEvent *event);
    void release();
    void applyFaded();
    void noteChecked(QToolButton *button, bool on);
    void paintChecked(QPainter &painter) const; // the multi-choice ovals
    [[nodiscard]] QToolButton *nearest(QPointF point) const;

    const Theme *m_theme;
    QGridLayout *m_grid;
    QVariantAnimation *m_slide;
    QRectF m_pill; // as last painted: where the next slide starts
    int m_columns = 0;
    int m_maxChecked = 0;
    std::vector<QToolButton *> m_checkOrder; // multi-choice: the checked ones, oldest first
    std::vector<QToolButton *> m_buttons;
    std::vector<const QToolButton *> m_alwaysStrong;
    std::vector<QToolButton *> m_faded;
    // A press on the checked button may turn into a drag.
    QToolButton *m_pressed = nullptr;
    QPointF m_pressPos;
    QPointF m_grabOffset;
    std::optional<QRectF> m_dragPill;
    bool m_landing = false; // the next slide settles a drag: spring curve, duration-normal
};

/// The hand-drawn marker oval that says "this one is on" (N 칠판): one turn and an overlapping tail round `rect`, in
/// the theme's marker colour, no fill. For a painter that marks something outside a SegmentFrame the same way.
void paintChalkOval(QPainter &painter, const QRectF &rect, const Theme &theme);

} // namespace cc::ui
