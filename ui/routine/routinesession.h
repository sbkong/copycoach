// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/score.h"
#include "core/routine/definition.h"
#include "core/routine/lick.h"
#include "core/routine/lickfile.h"
#include "core/routine/rhythm.h"
#include "core/routine/sequencer.h"
#include "core/routine/state.h"
#include "ui/routine/slotbuilder.h"

#include <QObject>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The routine workspace's one model (components.md section 1): the definition, the user's state, the derived
// slotList, the single selection, the playing slot, and the mute / solo masks. Views subscribe; none keeps its own.
namespace cc::ui
{

/// What 오늘 조정 sets at once (user 2026-12-06): today's keys, module 01's scale mode per key (paired by
/// position), the mode per module and the options per mode. Only today: another day starts on the plan.
struct TodayAdjustment { // NOLINT(bugprone-exception-escape) plain aggregate
    std::vector<theory::PitchClass> keys;
    std::map<theory::PitchClass, std::string> scaleModeByKey;
    std::map<std::string, std::string> moduleModes; // module id -> mode id
    std::map<std::string, std::map<std::string, std::string>> modeOptions; // mode id -> option -> value
};

class RoutineSession : public QObject
{
    Q_OBJECT
public:
    static constexpr int maxSlots = 8;

    /// Today as the state writes it ("2026-12-06").
    [[nodiscard]] static std::string localDay();

    RoutineSession(routine::RoutineDefinition definition, routine::RoutineState state, QObject *parent = nullptr);

    [[nodiscard]] const routine::RoutineDefinition &definition() const;
    [[nodiscard]] const theory::WeekdayPlan &todayPlan() const; // the weekday plan for today's date
    [[nodiscard]] const routine::RoutineState &state() const;
    [[nodiscard]] const routine::ModuleDefinition *module() const;
    [[nodiscard]] const routine::ModeDefinition *mode() const;
    [[nodiscard]] const std::vector<Slot> &slotList() const;
    [[nodiscard]] const theory::Tuning &tuning() const; // the lick's own while a lick is on screen

    /// Module 06's content (lick.md): the lick being practised, or none. The library sets it; the session moves it
    /// to the current key, shows its positions and plays its score.
    void setLick(std::optional<routine::Lick> lick);
    [[nodiscard]] const routine::Lick *lick() const;
    [[nodiscard]] bool onLick() const; // module 06 is on screen
    /// The same for either kind of registered content: a lick (module 06) or a rhythm pattern (module 07, kept in
    /// the lick's shape: rhythm.md section 14). A pattern is given notes in the current key by the mode (one note,
    /// scale, chord tones) and played as it is marked, straight or swung by the feel option (the module's, shared
    /// by its modes; not kept between runs).
    void setPhrase(routine::PhraseKind kind, std::optional<routine::Lick> phrase);
    [[nodiscard]] const routine::Lick *phrase(routine::PhraseKind kind) const;
    [[nodiscard]] bool onRhythm() const; // module 07 is on screen
    [[nodiscard]] bool onPhrase() const; // either: the score is the registered content, a slot is one of its bars
    [[nodiscard]] const routine::Lick *shownPhrase() const; // the one on screen now, or nullptr

    [[nodiscard]] int selectedSlot() const;
    [[nodiscard]] int playingSlot() const;
    /// Where slot k starts in the playable score, and which slot a measure belongs to (-1 when out of range).
    [[nodiscard]] int measureOfSlot(int slot) const;
    [[nodiscard]] int slotOfMeasure(int measure) const;
    [[nodiscard]] routine::PlaybackStyle playbackStyle() const;

    /// The playable score for the current slotList (one measure per slot, scale runs expanded).
    [[nodiscard]] model::Score buildScore() const;

    void setModule(const std::string &moduleId);
    void setMode(const std::string &modeId);
    void setOption(const std::string &name, const std::string &value);
    void setCurrentKey(theory::PitchClass key);
    void setKeys(const std::vector<theory::PitchClass> &keys);
    /// Today's weekday plan onto the session: its two keys, and on a non-review day module 01's scale mode;
    /// any per-key pairing is dropped. Marks the state as today's.
    void applyTodayPlan();
    void applyAdjustment(const TodayAdjustment &adjustment);
    void setTempo(double bpm);
    void setPlaybackStyle(routine::PlaybackStyle style);
    /// The scale drone (practice.scale-drone): a sustained root + fifth under the mode, so its colour is heard
    /// (user 2026-12-08). Module 01 only; a second voice in buildScore, played but not drawn on the fretboard.
    void setScaleDrone(bool on);
    [[nodiscard]] bool scaleDrone() const;
    /// Mirrors view.fretboard-root: hidden dots are not played either. Emits slotsChanged so the score is rebuilt.
    void setRootDisplay(RootDisplay display);
    [[nodiscard]] RootDisplay rootDisplay() const;
    void setSelectedSlot(int slot);
    void setPlayingSlot(int slot); // -1 when stopped
    void setPlayingMeasure(int measure); // from the engine's SlotChanged, which counts measures
    /// The playback position (from the engine), so the scale run can light the note being played and dash the
    /// rest (user 2026-12-07); nullopt when stopped. Emits playingSlotChanged only when the lit note changes.
    void setPlayingTick(std::optional<model::Tick> tick);
    /// The scale-run position sounding now, or nullopt (stopped, or not a scale). The fretboard lights it solid.
    [[nodiscard]] std::optional<theory::StringFret> playingScalePosition() const;
    /// Every position of the run sounding now: one for a scale or a rudiment, several for a lick's double stop,
    /// none during a lick's rest. nullopt when stopped or not on a run, which is when nothing is dimmed.
    [[nodiscard]] const std::optional<routine::Voicing> &playingPositions() const;

    /// Rhythm module: the patterns of the page on screen picked to be played alone (rhythm.md section 19), by
    /// number, in the order picked. Picked: only they are played, joined in the page's order and repeated; none:
    /// the page. They last while their page is the one practised and are not kept between runs.
    [[nodiscard]] const std::vector<std::string> &pickedPatterns() const;
    void togglePattern(const std::string &number);
    void pickPatternsThrough(const std::string &number); // from the one picked last to this one, as the page has them
    void clearPickedPatterns();
    /// What the engine plays: buildScore(), or only its picked patterns. Its ticks are the engine's; the score on
    /// screen keeps the page's, and these two go between them (a page tick in a pattern that is not played answers
    /// the next one that is).
    [[nodiscard]] model::Score playScore() const;
    [[nodiscard]] model::Tick shownTick(model::Tick playTick) const;
    [[nodiscard]] model::Tick playTick(model::Tick shownTick) const;
    /// Where the engine is to go for the slot (a bar of the page), when patterns are picked; nullopt when none
    /// are and the engine's own count of bars is the page's.
    [[nodiscard]] std::optional<model::Tick> playTickOfSlot(int slot) const;

signals:
    void pickedPatternsChanged();
    void slotsChanged(); // module, mode, option or key changed: everything derived is new
    void selectionChanged(int slot);
    void playingSlotChanged(int slot);
    void tempoChanged(double bpm);
    void playbackStyleChanged(cc::routine::PlaybackStyle style);

private:
    void rebuild();
    void updatePlay(); // the picked patterns that the page still has, and what they play
    [[nodiscard]] std::vector<Slot> lickSlots(); // moves the lick to the current key
    [[nodiscard]] routine::Voicing lickPositionsAt(model::Tick tick) const;
    [[nodiscard]] std::optional<routine::Voicing> runPositionAt(model::Tick tick) const;
    void applyModeDefaults();
    void restoreOptions(); // the current mode's remembered options, or none
    void setScaleMode(const std::string &value); // module 01's "mode", remembered and live
    void applyKeyScaleMode(); // the current key's paired scale mode, when there is one
    [[nodiscard]] routine::Voicing playedVoicing(const Slot &slot) const;
    [[nodiscard]] std::vector<model::MeasureSpec> runMeasures(const Slot &slot) const;
    [[nodiscard]] routine::Voicing scaleRunPositions() const; // the one scale slot's form up then down, else empty
    [[nodiscard]] std::vector<std::size_t> measureCounts() const;
    [[nodiscard]] routine::Voicing droneVoicing() const; // the modal tonic's root + fifth, low, for the drone
    void addDrone(model::Score &score, model::IdGenerator &ids) const; // a sustained voice 2 under the scale

    routine::RoutineDefinition m_definition;
    routine::RoutineState m_state;
    theory::Tuning m_tuning;
    std::vector<Slot> m_slots;
    int m_selected = 0;
    int m_playing = -1;
    std::optional<routine::Voicing> m_playingPositions; // the run's notes sounding now
    std::optional<routine::Lick> m_lick; // module 06's content
    std::optional<routine::Lick> m_rhythm; // module 07's content
    model::Score m_lickScore; // the content on screen as it is played: the lick in the current key, the pattern voiced
    std::vector<routine::NoteEvent> m_lickEvents; // its notes by tick, for the lit dots
    std::vector<std::string> m_picked; // module 07: pattern numbers picked on the page, in the order picked
    routine::PickedPlay m_play; // what they play and where it stands in the page; empty when none is picked
    routine::PlaybackStyle m_style = routine::PlaybackStyle::Chord;
    RootDisplay m_rootDisplay = RootDisplay::Show;
    bool m_drone = true; // the scale drone, on by default (practice.scale-drone)
};

} // namespace cc::ui
