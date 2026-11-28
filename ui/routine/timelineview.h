// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

class QLabel;
class QToolButton;
class QVBoxLayout;

// Timeline (components.md section 2.3): one cell per slot with its colour bar and "I (Cmaj7)", the current
// cell outlined in accent, and a playhead at the transport position. Click = select, double-click = seek.
// TimelineDock puts the Arp / Chord switch in front of it: the chord strip that used to hold it (and the
// per-slot mute / solo) was dropped 2026-11-27, the timeline already showed the same chords.
namespace cc::ui
{

class RoutineSession;
class Theme;

class TimelineView final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int cellHeight = 44;

    TimelineView(const Theme &theme, RoutineSession &session, QWidget *parent = nullptr);

    /// Playhead as a fraction 0..1 of the whole loop; negative hides it.
    void setProgress(double fraction);
    [[nodiscard]] QSize sizeHint() const override;

signals:
    void seekRequested(int slot);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    [[nodiscard]] int slotAt(int x) const;

    const Theme *m_theme;
    RoutineSession *m_session;
    double m_progress = -1.0;
};

class TimelineDock final : public QWidget
{
    Q_OBJECT
public:
    TimelineDock(const Theme &theme, RoutineSession &session, QWidget *parent = nullptr);

    [[nodiscard]] TimelineView *view() const;

signals:
    void reassignRequested(); // the "다시 배정" button; the shell triggers routine.today.reassign

private:
    [[nodiscard]] QVBoxLayout *todayColumn(const Theme &theme);
    void updateToday();
    void syncStyle();

    RoutineSession *m_session;
    QLabel *m_today; // "토요일 · 복습 · C · F" (user 2026-11-28: out of the navigator, above the timeline)
    QToolButton *m_reassign;
    QToolButton *m_arp;
    QToolButton *m_chord;
    TimelineView *m_view;
};

} // namespace cc::ui
