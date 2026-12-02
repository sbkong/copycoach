// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"

#include <QWidget>

#include <filesystem>
#include <optional>

// The routine timeline as a line of music (user 2026-11-29, mockup A): the same Score the engine plays, one
// chord symbol per slot, engraved by the copy workspace's ScoreView. Notation or TAB per the view.routine-staff
// setting. No fill on the current bar (user): the playhead line stands at the selected slot while stopped
// and slides while playing. Click = select the slot, double click = seek there.
namespace cc::ui
{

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

signals:
    void seekRequested(int slot);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    [[nodiscard]] static int fontScaleFor(int widthPx);
    void rebuild();
    void showPosition();
    void fitHeight();

    const Theme *m_theme;
    Settings *m_settings;
    RoutineSession *m_session;
    ScoreView *m_view;
    std::optional<model::Tick> m_playhead;
};

} // namespace cc::ui
