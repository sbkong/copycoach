// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "generated/tokens.h"

#include <QPoint>
#include <QWidget>

#include <filesystem>
#include <optional>
#include <set>

// The routine timeline as a line of music (user 2026-11-29, mockup A): the same Score the engine plays, one
// chord symbol per slot, engraved by the copy workspace's ScoreView. Notation or TAB per the view.routine-staff
// setting. No fill on the current bar (user): the playhead line stands at the selected slot while stopped
// and slides while playing. Click = select the slot and seek to the clicked note (user 2026-12-06). The pointer over a
// chord name raises the chord balloon (ChordBalloon: name, roman numeral, string, the voicing's mini fingering) — user
// 2026-12-05, request 4.
namespace cc::ui
{

class ChordBalloon;
class ChordLegend;
class PickBar;
class RoutineSession;
class ScoreView;
class Settings;
class Theme;

class RoutineScoreStrip final : public QWidget
{
    Q_OBJECT
public:
    RoutineScoreStrip(const Theme &theme,
                      Settings &settings,
                      RoutineSession &session,
                      const std::filesystem::path &verovioResources,
                      QWidget *parent = nullptr);

    /// The engine's position while playing; nullopt puts the line back on the selected slot.
    void setPlayheadTick(std::optional<model::Tick> tick);
    [[nodiscard]] ScoreView *view() const;
    [[nodiscard]] bool tabShown() const;
    /// Alone, the strip is exactly as tall as its engraving. In a pane (RoutinePanes) it takes the pane's height
    /// instead, scrolls when the music is taller, and only says what height the engraving wants.
    void setFreeHeight(bool on);
    [[nodiscard]] int wantedHeight() const;
    [[nodiscard]] QSize sizeHint() const override;
    /// The pointer at a viewport point of the view: over a chord name the balloon shows that slot, else hides.
    void hoverAt(QPoint viewportPoint);
    void hideBalloon();
    [[nodiscard]] const ChordBalloon *balloon() const; // nullptr until the first hover
    [[nodiscard]] const ChordLegend *legend() const; // the key to the chord colours; hidden when there are none
    [[nodiscard]] PickBar *pickBar() const; // rhythm module: the two views and what is picked; hidden elsewhere

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    /// A click: the clicked note's tick, or the start of the clicked bar (user 2026-12-06 "음표를 누르면
    /// 플레이헤드가 해당 음표로").
    void seekRequested(model::Tick tick);
    void heightWanted(int height); // the engraving's height changed

private:
    void rebuild();
    void showPosition();
    void fitHeight();
    void colorChords();
    void showPicked();
    void wireClicks(); // the function colour behind each chord name (shell and triad modules)
    void showLegend(const std::set<theme::Token> &used);
    void wantHeight(int height);
    [[nodiscard]] int slotOfChord(const std::string &elementId) const;

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    ScoreView *m_view;
    ChordLegend *m_legend;
    PickBar *m_pickBar;
    std::optional<model::Tick> m_playhead;
    int m_wanted = 0; // the engraving's height
    bool m_free = false;
    ChordBalloon *m_balloon = nullptr; // a child of the window, made on first use
};

} // namespace cc::ui
