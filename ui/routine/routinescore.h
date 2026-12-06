// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"

#include <QPoint>
#include <QWidget>

#include <filesystem>
#include <optional>

// The routine timeline as a line of music (user 2026-11-29, mockup A): the same Score the engine plays, one
// chord symbol per slot, engraved by the copy workspace's ScoreView. Notation or TAB per the view.routine-staff
// setting. No fill on the current bar (user): the playhead line stands at the selected slot while stopped
// and slides while playing. Click = select the slot and seek there (user 2026-12-06). The pointer over a chord name
// raises the chord balloon (ChordBalloon: name, roman numeral, string, the voicing's mini fingering) — user
// 2026-12-05, request 4.
namespace cc::ui
{

class ChordBalloon;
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
    /// The pointer at a viewport point of the view: over a chord name the balloon shows that slot, else hides.
    void hoverAt(QPoint viewportPoint);
    void hideBalloon();
    [[nodiscard]] const ChordBalloon *balloon() const; // nullptr until the first hover

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void seekRequested(int slot);

private:
    void rebuild();
    void showPosition();
    void fitHeight();
    [[nodiscard]] int slotOfChord(const std::string &elementId) const;

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    ScoreView *m_view;
    std::optional<model::Tick> m_playhead;
    ChordBalloon *m_balloon = nullptr; // a child of the window, made on first use
};

} // namespace cc::ui
