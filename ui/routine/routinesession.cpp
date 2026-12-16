// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/routinesession.h"

#include "core/model/duration.h"
#include "core/model/scorebuilder.h"
#include "core/routine/rhythm.h"
#include "core/routine/rhythmtext.h"

#include <QDate>

#include <algorithm>
#include <set>
#include <utility>

namespace cc::ui
{

namespace
{
constexpr const char *scaleModeId = "diagonal"; // module 01's one mode: its "mode" option is the scale mode

void tieIntoNext(std::vector<model::Beat> &beats) // the drone holds across the barline: one unbroken note
{
    if (!beats.empty()) {
        for (model::Note &note : beats.back().notes) {
            note.tieToNext = true;
        }
    }
}

/// Move the drone score's beats into the main score as `droneTrack`, tying each measure's last beat into the next
/// so the whole-note drone reads and sounds as one unbroken note (user 2026-12-09).
void mergeDroneStaff(model::Score &score, model::Score &droneScore, std::size_t droneTrack)
{
    for (std::size_t m = 0; m < score.measures.size() && m < droneScore.measures.size(); ++m) {
        std::vector<model::Beat> &beats = droneScore.measures[m].beats;
        if (m + 1 < score.measures.size()) {
            tieIntoNext(beats);
        }
        for (model::Beat &beat : beats) {
            beat.track = droneTrack; // a second staff (a duet), so the drone never collides with the melody
            score.measures[m].beats.push_back(std::move(beat));
        }
    }
}
} // namespace

RoutineSession::RoutineSession(routine::RoutineDefinition definition, routine::RoutineState state, QObject *parent)
    : QObject(parent)
    , m_definition(std::move(definition))
    , m_state(std::move(state))
    , m_tuning(theory::Tuning::standardSix())
{
    if (module() == nullptr && !m_definition.modules.empty()) {
        m_state.moduleId = m_definition.modules.front().id;
    }
    if (mode() == nullptr && module() != nullptr && !module()->modes.empty()) {
        m_state.modeId = module()->modes.front().id;
    }
    if (m_state.keys.empty()) {
        m_state.keys.push_back(m_state.currentKey);
    }
    applyModeDefaults(); // a loaded state may lack options or carry another mode's values (user 2026-11-27:
                         // the inspector showed no selection, and "upper" from another mode drew no layer)
    applyModeDefaults();
    rebuild();
}

std::string RoutineSession::localDay()
{
    return QDate::currentDate().toString(Qt::ISODate).toStdString();
}

const routine::RoutineDefinition &RoutineSession::definition() const
{
    return m_definition;
}

const theory::WeekdayPlan &RoutineSession::todayPlan() const
{
    const int qtDay = QDate::currentDate().dayOfWeek(); // 1 = Monday .. 7 = Sunday
    return m_definition.weekdayPlan[static_cast<std::size_t>(qtDay % 7)];
}

const routine::RoutineState &RoutineSession::state() const
{
    return m_state;
}

const routine::ModuleDefinition *RoutineSession::module() const
{
    const auto it = std::ranges::find(m_definition.modules, m_state.moduleId, &routine::ModuleDefinition::id);
    return it == m_definition.modules.end() ? nullptr : &*it;
}

const routine::ModeDefinition *RoutineSession::mode() const
{
    const routine::ModuleDefinition *mod = module();
    if (mod == nullptr) {
        return nullptr;
    }
    const auto it = std::ranges::find(mod->modes, m_state.modeId, &routine::ModeDefinition::id);
    return it == mod->modes.end() ? nullptr : &*it;
}

const std::vector<Slot> &RoutineSession::slotList() const
{
    return m_slots;
}

const theory::Tuning &RoutineSession::tuning() const
{
    const bool ownTuning = onPhrase() && !m_lickScore.tracks.empty();
    return ownTuning ? m_lickScore.tracks.front().tuning : m_tuning;
}

bool RoutineSession::onLick() const
{
    return m_state.moduleId == "06";
}

bool RoutineSession::onRhythm() const
{
    return m_state.moduleId == "07";
}

bool RoutineSession::onPhrase() const
{
    return onLick() || onRhythm();
}

void RoutineSession::setLick(std::optional<routine::Lick> lick)
{
    setPhrase(routine::PhraseKind::Lick, std::move(lick));
}

const routine::Lick *RoutineSession::lick() const
{
    return phrase(routine::PhraseKind::Lick);
}

void RoutineSession::setPhrase(routine::PhraseKind kind, std::optional<routine::Lick> phrase)
{
    const bool rhythm = kind == routine::PhraseKind::Rhythm;
    std::optional<routine::Lick> &held = rhythm ? m_rhythm : m_lick;
    const std::string before = held ? held->id : std::string();
    held = std::move(phrase);
    (rhythm ? m_state.rhythmId : m_state.lickId) = held ? held->id : std::string();
    const bool leftPicked = rhythm && m_showPicked; // a page was chosen: it is what the user wants to see
    if (rhythm) {
        m_showPicked = false;
        m_pickAnchor.clear();
    }
    if (rhythm && (leftPicked || m_state.rhythmId != before)) {
        followShownFeel(); // another page: the feel is the one it is marked with
    }
    if (rhythm ? onRhythm() : onLick()) {
        rebuild();
    }
    if (leftPicked) {
        emit pickedPatternsChanged();
    }
}

const routine::Lick *RoutineSession::phrase(routine::PhraseKind kind) const
{
    const std::optional<routine::Lick> &held = kind == routine::PhraseKind::Rhythm ? m_rhythm : m_lick;
    return held ? &*held : nullptr;
}

const routine::Lick *RoutineSession::shownPhrase() const
{
    if (!onPhrase()) {
        return nullptr;
    }
    if (onRhythm() && showingPicked()) {
        return &m_pickedPage; // the picked patterns together, as one page
    }
    return phrase(onRhythm() ? routine::PhraseKind::Rhythm : routine::PhraseKind::Lick);
}

namespace
{

routine::RhythmVoice voiceOf(const std::string &modeId)
{
    if (modeId == "scale") {
        return routine::RhythmVoice::Scale;
    }
    return modeId == "chord-tone" ? routine::RhythmVoice::ChordTone : routine::RhythmVoice::OneNote;
}

/// The rhythm module's feel belongs to the module, not to one of its modes: set under one, it holds under all.
constexpr const char *feelOption = "feel";

/// What the score says of a pattern that is swung, where its number used to stand (user 2026-12-16: no numbers
/// on the score, and "Swing feel" where it applies; a straight pattern says nothing).
constexpr const char *swingFeelMark = "Swing feel";
constexpr const char *rhythmModuleId = "07";

} // namespace

/// The content on screen as it is played, one slot a bar (lick.md section 16.6): a lick moved to the key being
/// practised, or a rhythm pattern given the mode's notes in that key and the feel option's way of playing. Nothing
/// registered: no slot, so the board and the strip are empty.
std::vector<Slot> RoutineSession::lickSlots()
{
    m_lickScore = {};
    m_lickEvents.clear();
    const routine::Lick *shown = shownPhrase();
    if (shown == nullptr) {
        return {};
    }
    if (onRhythm()) {
        m_lickScore =
            routine::voicedPattern(shown->score, m_state.currentKey, voiceOf(m_state.modeId), shownFeel(), m_tuning);
        for (model::Section &pattern : m_lickScore.sections) {
            const bool swung = m_lickScore.swingAt(pattern.startMeasure) != model::straightSwing;
            pattern.name = swung ? swingFeelMark : "";
        }
    } else {
        m_lickScore = routine::transposedLick(*shown, m_state.currentKey);
    }
    for (model::Track &track : m_lickScore.tracks) {
        track.name.clear(); // no part name in front of the routine strip
    }
    m_lickEvents = routine::noteEvents(m_lickScore);
    return cc::ui::lickSlots(m_lickScore, QString::fromStdString(shown->name), m_state.currentKey);
}

int RoutineSession::selectedSlot() const
{
    return m_selected;
}

int RoutineSession::playingSlot() const
{
    return m_playing;
}

/// Measures each slot takes in the playable score: one, or the length of a scale run (sequencer.h).
std::vector<std::size_t> RoutineSession::measureCounts() const
{
    std::vector<std::size_t> counts;
    counts.reserve(m_slots.size());
    for (const Slot &slot : m_slots) {
        if (onPhrase()) {
            counts.push_back(1); // a lick's or a pattern's slots are its bars
            continue;
        }
        counts.push_back(slot.isScaleRun ? runMeasures(slot).size() : 1);
    }
    return counts;
}

int RoutineSession::measureOfSlot(int slot) const
{
    const std::vector<std::size_t> counts = measureCounts();
    if (slot < 0 || std::cmp_greater_equal(slot, counts.size())) {
        return -1;
    }
    std::size_t measure = 0;
    for (std::size_t k = 0; std::cmp_less(k, slot); ++k) {
        measure += counts[k];
    }
    return static_cast<int>(measure);
}

int RoutineSession::slotOfMeasure(int measure) const
{
    if (measure < 0) {
        return -1;
    }
    std::size_t first = 0;
    const std::vector<std::size_t> counts = measureCounts();
    for (std::size_t slot = 0; slot < counts.size(); ++slot) {
        if (std::cmp_less(measure, first + counts[slot])) {
            return static_cast<int>(slot);
        }
        first += counts[slot];
    }
    return -1;
}

routine::PlaybackStyle RoutineSession::playbackStyle() const
{
    return m_style;
}

/// The positions that sound for a slot: the dots the root display option leaves on.
routine::Voicing RoutineSession::playedVoicing(const Slot &slot) const
{
    routine::Voicing voicing;
    for (const SlotNote &note : slot.notes) {
        if (noteShown(note, m_rootDisplay)) {
            voicing.push_back(note.position);
        }
    }
    return voicing;
}

/// A run slot's measures: a rudiment's picking pattern (every note, with its stroke), or the scale up and down.
std::vector<model::MeasureSpec> RoutineSession::runMeasures(const Slot &slot) const
{
    if (slot.pickStrokes.empty()) {
        return routine::scaleRunMeasures(playedVoicing(slot), m_state.timeSig);
    }
    return routine::patternMeasures(slot.pattern, slot.pickStrokes, m_state.timeSig);
}

model::Score RoutineSession::buildScore() const
{
    if (onPhrase()) { // a lick or a pattern is played as it was written, at the tempo on screen (lick.md section 5)
        model::Score score = m_slots.empty() ? model::Score{} : m_lickScore;
        score.initialTempoBpm = m_state.tempoBpm;
        for (model::Measure &measure : score.measures) {
            measure.tempoBpm.reset();
        }
        return score;
    }
    model::ScoreSpec spec;
    spec.timeSig = m_state.timeSig;
    spec.tempoBpm = m_state.tempoBpm;
    spec.tuning = m_tuning;
    for (const Slot &slot : m_slots) {
        const auto measures = slot.isScaleRun ? runMeasures(slot)
                                              : routine::slotMeasures({playedVoicing(slot)}, m_state.timeSig, m_style);
        spec.measures.insert(spec.measures.end(), measures.begin(), measures.end());
    }
    model::IdGenerator ids;
    model::Score score = model::buildScore(spec, ids);
    for (model::Track &track : score.tracks) {
        track.name.clear(); // no part name in front of the routine strip's one system
    }
    // One chord symbol per slot on its first bar (the routine strip shows it; the engine ignores it).
    for (std::size_t i = 0; i < m_slots.size(); ++i) {
        const auto measure = static_cast<std::size_t>(measureOfSlot(static_cast<int>(i)));
        if (measure < score.measures.size()) {
            score.measures[measure].chords.push_back({ids.next(), 0, m_slots[i].name.toStdString()});
        }
    }
    if (m_drone && m_slots.size() == 1 && m_slots.front().isScaleRun && m_slots.front().pickStrokes.empty()) {
        addDrone(score, ids); // the scale becomes a duet: the run over a sustained root + fifth
    }
    return score;
}

/// The modal tonic's root (lowest string) and fifth (the string above), low, so the drone sits under the run.
routine::Voicing RoutineSession::droneVoicing() const
{
    const int lowest = m_tuning.stringCount();
    if (lowest < 2) {
        return {};
    }
    const theory::PitchClass tonic = m_state.currentKey;
    const theory::PitchClass fifth = theory::wrapPitchClass(tonic + 7);
    const int rootFret = m_tuning.nearestFret(lowest, tonic, 0);
    const int fifthFret = m_tuning.nearestFret(lowest - 1, fifth, rootFret);
    return {theory::StringFret{lowest, rootFret}, theory::StringFret{lowest - 1, fifthFret}};
}

/// A measure-length root+fifth in voice 2 of every measure (built as its own score, then merged), so noteEvents
/// plays it and the strip draws the duet; the fretboard, which reads the slot notes, is untouched.
void RoutineSession::addDrone(model::Score &score, model::IdGenerator &ids) const
{
    const routine::Voicing drone = droneVoicing();
    const auto measures = routine::slotMeasures({drone}, m_state.timeSig, routine::PlaybackStyle::Chord);
    if (drone.empty() || measures.empty()) {
        return;
    }
    model::ScoreSpec spec;
    spec.timeSig = m_state.timeSig;
    spec.tuning = m_tuning;
    spec.measures.assign(score.measures.size(), measures.front());
    model::Score droneScore = model::buildScore(spec, ids);
    const std::size_t droneTrack = score.tracks.size();
    model::Track track = droneScore.tracks.front(); // same tuning; its own staff below the run
    track.id = ids.next();
    track.name.clear();
    score.tracks.push_back(track);
    mergeDroneStaff(score, droneScore, droneTrack);
}

/// Options the mode defines but the state lacks get the first listed value (first = default, routine.md 4).
void RoutineSession::applyModeDefaults()
{
    const routine::ModeDefinition *m = mode();
    if (m == nullptr) {
        return;
    }
    for (const auto &[name, values] : m->options) {
        const auto it = m_state.options.find(name);
        const bool valid = it != m_state.options.end() && std::ranges::find(values, it->second) != values.end();
        if (!valid && !values.empty()) {
            m_state.options[name] = values.front();
        }
    }
}

void RoutineSession::rebuild()
{
    if (m_showPicked) {
        refreshPickedPage(); // what lickSlots puts on screen
    }
    m_block.reset(); // it was dragged on the score that is being replaced
    m_slots = onPhrase() ? lickSlots() : buildSlots(m_state, m_tuning);
    m_selected = m_slots.empty() ? -1 : std::clamp(m_selected, 0, static_cast<int>(m_slots.size()) - 1);
    updatePlay();
    emit slotsChanged();
    emit selectionChanged(m_selected);
}

/// The module's remembered mode (오늘 조정 or the last visit), else its first.
void RoutineSession::setModule(const std::string &moduleId)
{
    if (moduleId == m_state.moduleId) {
        return;
    }
    m_state.moduleId = moduleId;
    m_state.modeId = module() != nullptr && !module()->modes.empty() ? module()->modes.front().id : std::string();
    if (const auto chosen = m_state.moduleModes.find(moduleId); chosen != m_state.moduleModes.end()) {
        const bool known = module() != nullptr
            && std::ranges::find(module()->modes, chosen->second, &routine::ModeDefinition::id)
                != module()->modes.end();
        m_state.modeId = known ? chosen->second : m_state.modeId;
    }
    restoreOptions();
    applyModeDefaults();
    rebuild();
}

void RoutineSession::setMode(const std::string &modeId)
{
    if (modeId == m_state.modeId) {
        return;
    }
    m_state.modeId = modeId;
    m_state.moduleModes[m_state.moduleId] = modeId;
    restoreOptions();
    applyModeDefaults();
    rebuild();
}

void RoutineSession::restoreOptions()
{
    const auto it = m_state.modeOptions.find(m_state.modeId);
    m_state.options = it == m_state.modeOptions.end() ? std::map<std::string, std::string>{} : it->second;
}

void RoutineSession::setOption(const std::string &name, const std::string &value)
{
    if (m_state.options[name] == value) {
        return;
    }
    m_state.options[name] = value;
    m_state.modeOptions[m_state.modeId] = m_state.options;
    m_feelFollows = m_feelFollows && name != feelOption; // said by hand: the whole page is played that way
    if (const routine::ModuleDefinition *mod = module(); name == feelOption && mod != nullptr) {
        for (const routine::ModeDefinition &other : mod->modes) {
            m_state.modeOptions[other.id][name] = value;
        }
    }
    if (name == "mode" && m_state.modeId == scaleModeId && m_state.scaleModeByKey.contains(m_state.currentKey)) {
        m_state.scaleModeByKey[m_state.currentKey] = value; // the pairing follows a change made by hand
    }
    rebuild();
}

void RoutineSession::setCurrentKey(theory::PitchClass key)
{
    if (key == m_state.currentKey) {
        return;
    }
    m_state.currentKey = key;
    applyKeyScaleMode();
    rebuild();
}

void RoutineSession::setScaleMode(const std::string &value)
{
    m_state.modeOptions[scaleModeId]["mode"] = value;
    if (m_state.modeId == scaleModeId) {
        m_state.options["mode"] = value;
    }
}

void RoutineSession::applyKeyScaleMode()
{
    const auto it = m_state.scaleModeByKey.find(m_state.currentKey);
    if (it != m_state.scaleModeByKey.end()) {
        setScaleMode(it->second);
    }
}

void RoutineSession::applyTodayPlan()
{
    const theory::WeekdayPlan &plan = todayPlan();
    m_state.day = localDay();
    m_state.keys = {plan.keys[0], plan.keys[1]};
    m_state.scaleModeByKey.clear();
    if (!plan.review) {
        setScaleMode(std::to_string(plan.mode));
    }
    if (std::ranges::find(m_state.keys, m_state.currentKey) == m_state.keys.end()) {
        m_state.currentKey = m_state.keys.front();
    }
    rebuild();
}

/// Keys, pairing, modes and options at once; the current module takes its chosen mode and the current key its
/// paired scale mode, then everything derived is rebuilt once.
void RoutineSession::applyAdjustment(const TodayAdjustment &adjustment)
{
    m_state.day = localDay();
    if (!adjustment.keys.empty()) {
        m_state.keys = adjustment.keys;
    }
    m_state.scaleModeByKey = adjustment.scaleModeByKey;
    for (const auto &[moduleId, modeId] : adjustment.moduleModes) {
        m_state.moduleModes[moduleId] = modeId;
    }
    for (const auto &[modeId, options] : adjustment.modeOptions) {
        for (const auto &[name, value] : options) {
            m_state.modeOptions[modeId][name] = value;
        }
    }
    if (const auto chosen = m_state.moduleModes.find(m_state.moduleId); chosen != m_state.moduleModes.end()) {
        m_state.modeId = chosen->second;
    }
    restoreOptions();
    applyModeDefaults();
    if (std::ranges::find(m_state.keys, m_state.currentKey) == m_state.keys.end()) {
        m_state.currentKey = m_state.keys.front();
    }
    applyKeyScaleMode();
    rebuild();
}

void RoutineSession::setKeys(const std::vector<theory::PitchClass> &keys)
{
    if (keys.empty() || keys == m_state.keys) {
        return;
    }
    m_state.keys = keys;
    if (std::ranges::find(keys, m_state.currentKey) == keys.end()) {
        setCurrentKey(keys.front()); // rebuilds and signals
        return;
    }
    emit slotsChanged(); // the key set alone is news too: the today row compares it with the plan (2026-11-29)
}

void RoutineSession::setTempo(double bpm)
{
    const double clamped = std::clamp(bpm, theory::tempoMinBpm, theory::tempoMaxBpm);
    if (qFuzzyCompare(clamped, m_state.tempoBpm)) {
        return;
    }
    m_state.tempoBpm = clamped;
    emit tempoChanged(clamped);
}

void RoutineSession::setPlaybackStyle(routine::PlaybackStyle style)
{
    if (style == m_style) {
        return;
    }
    m_style = style;
    emit playbackStyleChanged(style);
}

void RoutineSession::setScaleDrone(bool on)
{
    if (on == m_drone) {
        return;
    }
    m_drone = on;
    emit slotsChanged(); // the score (and so the played sequence) gains or loses the drone voice
}

bool RoutineSession::scaleDrone() const
{
    return m_drone;
}

void RoutineSession::setRootDisplay(RootDisplay display)
{
    if (display == m_rootDisplay) {
        return;
    }
    m_rootDisplay = display;
    emit slotsChanged();
}

RootDisplay RoutineSession::rootDisplay() const
{
    return m_rootDisplay;
}

void RoutineSession::setSelectedSlot(int slot)
{
    if (slot < 0 || std::cmp_greater_equal(slot, m_slots.size()) || slot == m_selected) {
        return;
    }
    m_selected = slot;
    emit selectionChanged(slot);
}

void RoutineSession::setPlayingSlot(int slot)
{
    if (slot == m_playing) {
        return;
    }
    m_playing = slot;
    emit playingSlotChanged(slot);
}

void RoutineSession::setPlayingMeasure(int measure)
{
    // with patterns picked the engine counts the bars it plays; the slot is the bar of the page
    const bool played = measure >= 0 && std::cmp_less(measure, m_play.measures.size());
    setPlayingSlot(
        slotOfMeasure(played ? static_cast<int>(m_play.measures[static_cast<std::size_t>(measure)]) : measure));
}

std::vector<std::string> RoutineSession::pickedPatterns() const
{
    std::vector<std::string> numbers;
    numbers.reserve(m_picks.size());
    for (const PickedPattern &pick : m_picks) {
        numbers.push_back(pick.number);
    }
    return numbers;
}

std::vector<std::string> RoutineSession::pickedOnPage() const
{
    std::vector<std::string> numbers;
    for (const PickedPattern &pick : m_picks) {
        if (!m_showPicked && m_rhythm && pick.page == m_rhythm->id) {
            numbers.push_back(pick.number);
        }
    }
    return numbers;
}

/// Following: every pattern as it is marked. Once the user picked a feel, all of what is on screen is played so.
routine::RhythmFeel RoutineSession::shownFeel() const
{
    if (m_feelFollows) {
        return routine::RhythmFeel::Written;
    }
    const auto feel = m_state.options.find(feelOption);
    const bool swing = feel != m_state.options.end() && feel->second == "swing";
    return swing ? routine::RhythmFeel::Swing : routine::RhythmFeel::Straight;
}

/// The feel option shows what the content on screen is marked with (its first pattern's, where a page changes on
/// the way) and the patterns are played as marked, until the user picks a feel (user 2026-12-16: no "기본"; the
/// score says which, and that one is selected).
void RoutineSession::followShownFeel()
{
    m_feelFollows = true;
    const routine::Lick *shown = showingPicked() ? &m_pickedPage : phrase(routine::PhraseKind::Rhythm);
    const bool swing = shown != nullptr && shown->score.initialSwingRatio != model::straightSwing;
    const std::string value = swing ? "swing" : "straight";
    const auto rhythm = std::ranges::find(m_definition.modules, rhythmModuleId, &routine::ModuleDefinition::id);
    if (rhythm != m_definition.modules.end()) {
        for (const routine::ModeDefinition &mode : rhythm->modes) {
            m_state.modeOptions[mode.id][feelOption] = value;
        }
    }
    if (onRhythm()) {
        m_state.options[feelOption] = value;
    }
}

bool RoutineSession::showingPicked() const
{
    return m_showPicked && !m_picks.empty();
}

/// With a block the engine gets all of what is on screen and loops the block's stretch of it. Else the page view
/// plays the page's own picked patterns, or all of it when it has none picked; the view of the picked plays
/// everything it shows.
void RoutineSession::updatePlay()
{
    m_play = {};
    m_shownStarts.clear();
    const std::vector<std::string> here = onRhythm() && !m_block ? pickedOnPage() : std::vector<std::string>{};
    if (here.empty()) {
        return;
    }
    const model::Score shown = buildScore();
    m_play = routine::pickedPlay(shown, std::set<std::string>(here.begin(), here.end()));
    m_shownStarts.reserve(shown.measures.size());
    for (std::size_t m = 0; m < shown.measures.size(); ++m) {
        m_shownStarts.push_back(shown.measureStartTick(m));
    }
}

void RoutineSession::setPlayBlock(std::optional<std::pair<model::Tick, model::Tick>> ticks)
{
    if (ticks == m_block) {
        return;
    }
    m_block = std::move(ticks);
    updatePlay();
    emit playBlockChanged();
}

std::optional<std::pair<model::Tick, model::Tick>> RoutineSession::playBlock() const
{
    return m_block;
}

std::optional<std::pair<model::Tick, model::Tick>> RoutineSession::playBlockSounding() const
{
    if (!m_block) {
        return std::nullopt;
    }
    const model::Score shown = buildScore();
    return std::pair{routine::soundingTick(shown, m_block->first), routine::soundingTick(shown, m_block->second)};
}

/// The picked as one page of patterns in number order, each still under its number.
void RoutineSession::refreshPickedPage()
{
    routine::RhythmPage page;
    for (const PickedPattern &pick : m_picks) {
        routine::Lick pattern;
        pattern.name = pick.number;
        pattern.score = pick.bars;
        page.patterns.push_back(std::move(pattern));
    }
    m_pickedPage = routine::rhythmPageLick(std::move(page));
    m_pickedPage.id = "picked";
    m_pickedPage.name = tr("고른 패턴").toStdString();
    for (std::size_t i = 0; i < m_pickedPage.score.sections.size(); ++i) {
        m_pickedPage.score.sections[i].id = "pk-" + std::to_string(i); // two pages may both have a pattern 1
    }
}

bool RoutineSession::addPick(const std::string &number)
{
    if (!m_rhythm) {
        return false;
    }
    const std::string page = m_rhythm->id;
    routine::PickedPlay one = routine::pickedPlay(m_rhythm->score, {number});
    if (one.score.measures.empty()) {
        return false;
    }
    if (!m_picks.empty() && m_picks.front().bars.initialTimeSig != one.score.initialTimeSig) {
        emit pickRefused(); // one metronome, one meter (rhythm.md section 21)
        return false;
    }
    m_picks.push_back(PickedPattern{page, number, std::move(one.score)});
    std::ranges::stable_sort(m_picks, [](const PickedPattern &a, const PickedPattern &b) {
        const int left = QString::fromStdString(a.number).toInt();
        const int right = QString::fromStdString(b.number).toInt();
        return left != right ? left < right : a.page < b.page;
    });
    return true;
}

/// Nothing left: the page comes back. The view of the picked is built from them, so it is built again; the page
/// view only plays something else.
void RoutineSession::picksChanged()
{
    const bool shown = m_showPicked;
    m_showPicked = m_showPicked && !m_picks.empty();
    if (shown) {
        rebuild();
    } else {
        updatePlay();
    }
    emit pickedPatternsChanged();
}

void RoutineSession::togglePattern(const std::string &number)
{
    if (!m_rhythm) {
        return;
    }
    const auto at = std::ranges::find_if(m_picks, [this, &number](const PickedPattern &pick) {
        return pick.page == m_rhythm->id && pick.number == number;
    });
    if (at != m_picks.end()) {
        m_picks.erase(at);
    } else if (!addPick(number)) {
        return;
    }
    m_pickAnchor = number;
    picksChanged();
}

void RoutineSession::pickPatternsThrough(const std::string &number)
{
    if (!m_rhythm) {
        return;
    }
    const std::vector<model::Section> &patterns = m_rhythm->score.sections;
    const auto to = std::ranges::find(patterns, number, &model::Section::letter);
    const auto anchor = std::ranges::find(patterns, m_pickAnchor, &model::Section::letter);
    const auto from = anchor == patterns.end() ? to : anchor;
    if (to == patterns.end()) {
        return;
    }
    const std::vector<std::string> here = pickedOnPage();
    for (auto pattern = std::min(from, to); pattern <= std::max(from, to); ++pattern) {
        if (std::ranges::find(here, pattern->letter) == here.end() && !addPick(pattern->letter)) {
            return; // refused: another meter is picked
        }
    }
    m_pickAnchor = number;
    picksChanged();
}

/// In the page view the n-th number is the page's n-th pattern: on, off, or with Shift through to it. Among the
/// picked shown together it is the n-th of them, and a click takes it out.
void RoutineSession::pickSection(std::size_t section, bool extend)
{
    if (m_showPicked) {
        if (section < m_picks.size()) {
            m_picks.erase(m_picks.begin() + static_cast<std::ptrdiff_t>(section));
            picksChanged();
        }
        return;
    }
    if (section >= m_lickScore.sections.size()) {
        return;
    }
    const std::string number = m_lickScore.sections[section].letter;
    extend ? pickPatternsThrough(number) : togglePattern(number);
}

void RoutineSession::clearPickedPatterns()
{
    if (m_picks.empty()) {
        return;
    }
    m_picks.clear();
    m_pickAnchor.clear();
    picksChanged();
}

void RoutineSession::setShowingPicked(bool on)
{
    const bool wanted = on && !m_picks.empty();
    if (wanted == m_showPicked) {
        return;
    }
    m_showPicked = wanted;
    if (wanted) {
        refreshPickedPage();
    }
    followShownFeel();
    rebuild();
    emit pickedPatternsChanged();
}

model::Score RoutineSession::playScore() const
{
    model::Score shown = buildScore();
    if (m_play.spans.empty()) {
        return shown;
    }
    const std::vector<std::string> here = pickedOnPage();
    return routine::pickedPlay(shown, std::set<std::string>(here.begin(), here.end())).score;
}

model::Tick RoutineSession::shownTick(model::Tick playTick) const
{
    return routine::shownTickOf(m_play.spans, playTick);
}

model::Tick RoutineSession::playTick(model::Tick shownTick) const
{
    return routine::playTickOf(m_play.spans, shownTick);
}

std::optional<model::Tick> RoutineSession::playTickOfSlot(int slot) const
{
    const int measure = measureOfSlot(slot);
    if (m_play.spans.empty() || measure < 0 || std::cmp_greater_equal(measure, m_shownStarts.size())) {
        return std::nullopt;
    }
    return playTick(m_shownStarts[static_cast<std::size_t>(measure)]);
}

/// The scale slot's played positions in run order: up the form, then back down (the top note once), as the
/// sequencer plays them (sequencer.cpp scaleRunMeasures). A rudiment's pattern is already in playing order.
routine::Voicing RoutineSession::scaleRunPositions() const
{
    if (m_slots.size() != 1 || !m_slots.front().isScaleRun) {
        return {};
    }
    if (!m_slots.front().pickStrokes.empty()) {
        return m_slots.front().pattern;
    }
    routine::Voicing form = playedVoicing(m_slots.front());
    if (form.size() < 2) {
        return form;
    }
    routine::Voicing run = form;
    for (auto it = form.rbegin() + 1; it != form.rend(); ++it) { // iterate the form, not the growing run
        run.push_back(*it);
    }
    return run;
}

/// Every note of the lick ringing at the tick; none in a rest.
routine::Voicing RoutineSession::lickPositionsAt(model::Tick tick) const
{
    routine::Voicing positions;
    for (const routine::NoteEvent &event : m_lickEvents) {
        if (event.onTick <= tick && tick < event.offTick) {
            positions.push_back({event.string, event.fret});
        }
    }
    return positions;
}

/// The note of the scale run or the picking pattern at the tick; nullopt on a module without a run.
std::optional<routine::Voicing> RoutineSession::runPositionAt(model::Tick tick) const
{
    const routine::Voicing run = scaleRunPositions();
    const bool pattern = !run.empty() && !m_slots.front().pickStrokes.empty();
    // a scale run is one note per beat, played once; a picking pattern is shorter notes, the pass repeating
    const model::Dur noteDur = pattern ? routine::patternNoteDur(m_state.timeSig) : model::beatDur(m_state.timeSig);
    const model::Tick noteTicks = model::durationTicks(noteDur);
    if (run.empty() || noteTicks <= 0) {
        return std::nullopt;
    }
    const auto size = static_cast<std::int64_t>(run.size());
    const std::int64_t step = std::max<std::int64_t>(tick / noteTicks, 0);
    return routine::Voicing{run[static_cast<std::size_t>(pattern ? step % size : std::min(step, size - 1))]};
}

void RoutineSession::setPlayingTick(std::optional<model::Tick> tick)
{
    std::optional<routine::Voicing> positions;
    if (tick && onPhrase() && !m_slots.empty()) {
        positions = lickPositionsAt(*tick);
    } else if (tick) {
        positions = runPositionAt(*tick);
    }
    if (positions != m_playingPositions) {
        m_playingPositions = std::move(positions);
        emit playingSlotChanged(m_playing); // the fretboard refresh picks up the newly lit notes
    }
}

std::optional<theory::StringFret> RoutineSession::playingScalePosition() const
{
    const bool one = m_playingPositions && !m_playingPositions->empty();
    return one ? std::optional(m_playingPositions->front()) : std::nullopt;
}

const std::optional<routine::Voicing> &RoutineSession::playingPositions() const
{
    return m_playingPositions;
}

} // namespace cc::ui
