// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QElapsedTimer>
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
// elements"): a rounded outline around flat buttons, the chosen one filled with the selection colour and set
// in Body Strong. Replaces the three looks the routine had (auto-raise pairs, a tab bar, loose inspector rows).
// One frame = one auto-exclusive group, so two frames never uncheck each other. The frame paints the selection
// pill itself and slides it to a newly checked button like Apple's segmented control (user 2026-12-03
// "스르륵"): motion.duration-fast with the Windows decelerate curve. The pill can also be dragged (user
// 2026-12-03 "드래그 드랍하면 물리적 속도 가속도"): on release it lands on the button nearest to where its
// momentum would carry it, so a slow short drag falls back and a flick jumps a segment; it lands with a spring.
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
    /// A checkable, auto-exclusive button in the frame; `accessible` names it for tests and screen readers.
    QToolButton *addButton(const QString &text, const QString &accessible);
    /// Keeps the button in Body Strong whether or not it is checked (today's keys, user 2026-12-03).
    void setAlwaysStrong(const QToolButton *button);
    [[nodiscard]] const std::vector<QToolButton *> &buttons() const;
    /// Where the selection pill is drawn right now: under the checked button, under the pointer, or on its way.
    [[nodiscard]] QRectF highlightRect() const;

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Sample {
        QPointF pos;
        qint64 ms = 0;
    };

    [[nodiscard]] QRectF innerRect() const;
    void slideTo(const QToolButton *button);
    void pressOn(QToolButton *button, const QMouseEvent *event);
    void dragTo(const QMouseEvent *event);
    void release(const QMouseEvent *event);
    [[nodiscard]] QPointF releaseVelocity(QPointF at) const;
    [[nodiscard]] QToolButton *nearest(QPointF point) const;

    const Theme *m_theme;
    QGridLayout *m_grid;
    QVariantAnimation *m_slide;
    QRectF m_pill; // as last painted: where the next slide starts
    int m_columns = 0;
    std::vector<QToolButton *> m_buttons;
    std::vector<const QToolButton *> m_alwaysStrong;
    // A press on the checked button may turn into a drag; the samples give the velocity at release.
    QToolButton *m_pressed = nullptr;
    QPointF m_pressPos;
    QPointF m_grabOffset;
    std::optional<QRectF> m_dragPill;
    bool m_landing = false; // the next slide settles a drag: spring curve, duration-normal
    QElapsedTimer m_clock;
    std::vector<Sample> m_samples;
};

} // namespace cc::ui
