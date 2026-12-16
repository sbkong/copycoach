// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

class QLabel;
class QToolButton;

// The line above the rhythm module's score (docs/features/rhythm.md sections 19 to 22, the sample screen
// docs/ui/mockups/rhythm-pattern-play.html): which of the two views is up, 쪽 or 고른 것, and at the right how
// many patterns are picked beside the word that forgets them. Nothing picked: the sentence that says how to pick.
// Only there while the rhythm module is on screen.
namespace cc::ui
{

class RoutineSession;
class SegmentFrame;
class Theme;

class PickBar final : public QWidget
{
    Q_OBJECT
public:
    PickBar(const Theme &theme, RoutineSession &session, QWidget *parent = nullptr);

    [[nodiscard]] QToolButton *pageButton() const;
    [[nodiscard]] QToolButton *pickedButton() const;
    [[nodiscard]] QToolButton *clearButton() const;
    [[nodiscard]] QLabel *note() const;

signals:
    void nothingPicked(); // 고른 것 was pressed with nothing picked: the shell says how to pick

private:
    void sync();

    RoutineSession *m_session;
    SegmentFrame *m_views;
    QToolButton *m_page;
    QToolButton *m_pickedView;
    QLabel *m_note;
    QToolButton *m_clear;
};

} // namespace cc::ui
