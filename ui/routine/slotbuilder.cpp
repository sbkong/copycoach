// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/slotbuilder.h"

#include "ui/routine/optionnames.h"

#include "core/theory/chord.h"
#include "core/theory/rudiment.h"
#include "core/theory/scaleform.h"
#include "core/theory/shellvoicing.h"
#include "core/theory/triadcycle.h"

#include <QStringList>

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <vector>

namespace cc::ui
{

namespace
{

using theme::Token;
using theory::ChordQuality;
using theory::ChordTone;

QString option(const routine::RoutineState &state, const char *name, const char *fallback)
{
    const auto it = state.options.find(name);
    return QString::fromStdString(it == state.options.end() ? fallback : it->second);
}

QString qualitySuffix(ChordQuality quality)
{
    switch (quality) {
    case ChordQuality::Maj7:
        return QStringLiteral("maj7");
    case ChordQuality::Min7:
        return QStringLiteral("m7");
    case ChordQuality::Dom7:
        return QStringLiteral("7");
    case ChordQuality::Min7b5:
        return QStringLiteral("m7b5");
    case ChordQuality::Minor:
        return QStringLiteral("m");
    case ChordQuality::Diminished:
        return QStringLiteral("dim");
    case ChordQuality::Major:
        return {};
    }
    return {};
}

QString romanOf(int degree, ChordQuality quality)
{
    constexpr std::array<const char *, theory::degreesPerScale> numerals{"I", "II", "III", "IV", "V", "VI", "VII"};
    return QString::fromLatin1(numerals[theory::degreeIndex(degree)]) + qualitySuffix(quality);
}

QString toneLabel(ChordTone tone)
{
    switch (tone) {
    case ChordTone::Root:
        return QStringLiteral("R");
    case ChordTone::Third:
        return QStringLiteral("3");
    case ChordTone::Fifth:
        return QStringLiteral("5");
    case ChordTone::Seventh:
        return QStringLiteral("7");
    case ChordTone::Ninth:
        return QStringLiteral("9");
    case ChordTone::Thirteenth:
        return QStringLiteral("13");
    case ChordTone::FlatNinth:
        return QStringLiteral("b9");
    case ChordTone::FlatThirteenth:
        return QStringLiteral("b13");
    }
    return {};
}

Token degreeColorFor(ChordTone tone)
{
    switch (tone) {
    case ChordTone::Root:
        return Token::DegreeRootColor;
    case ChordTone::Third:
        return Token::DegreeThirdColor;
    case ChordTone::Fifth:
        return Token::DegreeFifthColor;
    case ChordTone::Seventh:
        return Token::DegreeSeventhColor;
    default:
        return Token::DegreeTensionColor;
    }
}

/// Which chord tone a fretted note is, by interval from the chord root.
ChordTone toneOf(theory::PitchClass root, ChordQuality quality, theory::PitchClass pitch)
{
    const int interval = theory::intervalUp(root, pitch);
    for (const ChordTone tone : {ChordTone::Root,
                                 ChordTone::Third,
                                 ChordTone::Fifth,
                                 ChordTone::Seventh,
                                 ChordTone::Ninth,
                                 ChordTone::FlatNinth,
                                 ChordTone::FlatThirteenth}) {
        if (theory::chordToneInterval(quality, tone) == interval) {
            return tone;
        }
    }
    return ChordTone::Thirteenth;
}

/// "V7/ii": the dominant of the target degree, lower case when the target chord is minor (section 2.5).
QString secondaryRoman(int target)
{
    constexpr std::array<const char *, theory::degreesPerScale> numerals{"I", "II", "III", "IV", "V", "VI", "VII"};
    QString numeral = QString::fromLatin1(numerals[theory::degreeIndex(target)]);
    if (theory::hasMinorThird(theory::diatonicSeventh(target))) {
        numeral = numeral.toLower();
    }
    return QStringLiteral("V7/") + numeral;
}

SlotNote chordNote(theory::StringFret position,
                   theory::PitchClass root,
                   ChordQuality quality,
                   DotKind kind,
                   const theory::Tuning &tuning)
{
    const theory::PitchClass pitch = tuning.pitchClassAt(position);
    const ChordTone tone = toneOf(root, quality, pitch);
    return SlotNote{position, toneLabel(tone), keyLabel(pitch), kind, tone == ChordTone::Root, degreeColorFor(tone)};
}

Slot shellSlot(const theory::ShellSlot &shell, const theory::Tuning &tuning)
{
    Slot slot;
    slot.name = chordLabel(theory::chordName(shell.rootPitchClass, shell.quality));
    slot.roman = shell.target == 0 ? romanOf(shell.degree, shell.quality) : secondaryRoman(shell.target);
    slot.rootString = shell.root.string == 6 ? QStringLiteral("6번줄") : QStringLiteral("5번줄"); // root's string
    // a secondary dominant is its own function, chromatic and outside the key (user 2026-12-15)
    slot.chordColor = shell.target == 0 ? chordColorForDegree(shell.degree) : Token::ChordSecondaryColor;
    for (const theory::StringFret &position : theory::shellNotes(shell, tuning)) {
        slot.notes.push_back(chordNote(position, shell.rootPitchClass, shell.quality, DotKind::Shell, tuning));
    }
    return slot;
}

void addUpperLayer(Slot &slot,
                   const theory::ShellSlot &shell,
                   const std::array<theory::UpperNote, 2> &upper,
                   const theory::Tuning &tuning)
{
    for (const theory::UpperNote &note : upper) {
        slot.notes.push_back(chordNote(note.position, shell.rootPitchClass, shell.quality, DotKind::Upper, tuning));
    }
}

/// Section 2.7 "upper four": the chord the notes above the root spell on their own (Cmaj9 = C + Em7, Em7 = E + G);
/// the note names when they spell no chord (G13: 3 7 13 9).
QString upperFourOf(const Slot &slot, const theory::Tuning &tuning)
{
    std::vector<theory::PitchClass> pitchClasses;
    QStringList names;
    for (const SlotNote &note : slot.notes) {
        if (!note.isRoot) {
            pitchClasses.push_back(tuning.pitchClassAt(note.position));
            names.append(note.noteName);
        }
    }
    const std::string name = theory::nameChordOf(pitchClasses);
    return name.empty() ? names.join(QStringLiteral("\u00b7")) : chordLabel(name);
}

/// Section 2.5: the shell note a secondary dominant changed is the one outside the key (tensions are not marked).
void markAlteredNotes(Slot &slot, theory::PitchClass key, const theory::Tuning &tuning)
{
    for (SlotNote &note : slot.notes) {
        note.altered = note.kind == DotKind::Shell && !theory::inMajorKey(key, tuning.pitchClassAt(note.position));
    }
}

std::vector<Slot> shellSlots(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const bool scaleOrder = option(state, "order", "circle5") == QStringLiteral("scale");
    const theory::LoopOrder order = scaleOrder ? theory::LoopOrder::Scale : theory::LoopOrder::Circle5;
    const bool upper = option(state, "upper", "off") == QStringLiteral("on");
    std::vector<Slot> result;
    for (const theory::ShellSlot &shell : theory::shellLoop(state.currentKey, order, tuning)) {
        Slot slot = shellSlot(shell, tuning);
        if (upper) {
            addUpperLayer(slot, shell, theory::upperNotes(shell, tuning), tuning);
            slot.upperFour = upperFourOf(slot, tuning);
        }
        result.push_back(std::move(slot));
    }
    return result;
}

std::vector<Slot> secondaryDominantSlots(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const QString upper = option(state, "upper", "off");
    const theory::TensionRule rule =
        upper == QStringLiteral("chromatic") ? theory::TensionRule::Chromatic : theory::TensionRule::Diatonic;
    std::vector<Slot> result;
    for (const theory::ShellSlot &shell : theory::secondaryDominantLoop(state.currentKey, tuning)) {
        Slot slot = shellSlot(shell, tuning);
        if (upper != QStringLiteral("off")) {
            addUpperLayer(slot, shell, theory::secondaryUpperNotes(shell, state.currentKey, rule, tuning), tuning);
            slot.upperFour = upperFourOf(slot, tuning);
        }
        markAlteredNotes(slot, state.currentKey, tuning);
        result.push_back(std::move(slot));
    }
    return result;
}

Token scaleDegreeColor(int modeDegree)
{
    switch (modeDegree) {
    case 1:
        return Token::DegreeRootColor;
    case 3:
        return Token::DegreeThirdColor;
    case 5:
        return Token::DegreeFifthColor;
    case 7:
        return Token::DegreeSeventhColor;
    default:
        return Token::DegreeTensionColor;
    }
}

QString modeName(int mode)
{
    constexpr std::array<const char *, theory::modeCount>
        names{"이오니안", "도리안", "프리지안", "리디안", "믹솔리디안", "에올리안", "로크리안"};
    return QString::fromUtf8(names[static_cast<std::size_t>(mode - 1)]);
}

/// The scale module's fingering pattern = its mode id (user 2026-12-07): 수직 · 수평 · 대각선.
std::vector<theory::ScaleNote>
scaleForm(const std::string &modeId, theory::PitchClass parent, theory::RootString rootOn, const theory::Tuning &tuning)
{
    if (modeId == "vertical") {
        return theory::verticalMajorForm(parent, rootOn, tuning);
    }
    if (modeId == "horizontal") {
        return theory::horizontalMajorForm(parent, rootOn, tuning);
    }
    return theory::diagonalMajorForm(parent, rootOn, tuning);
}

std::vector<Slot> scaleSlots(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const int mode = std::clamp(option(state, "mode", "1").toInt(), 1, theory::modeCount);
    const theory::RootString rootOn =
        option(state, "root_on", "5A") == QStringLiteral("6E") ? theory::RootString::Six : theory::RootString::Five;
    const theory::PitchClass parent = theory::parentMajorOf(state.currentKey, mode);
    Slot slot;
    slot.name = keyLabel(state.currentKey) + QLatin1Char(' ') + modeName(mode);
    slot.chordColor = Token::ChordTonicColor;
    slot.isScaleRun = true;
    const std::array<bool, theory::modeCount + 1> avoid = theory::avoidDegrees(mode);
    const int characteristic = theory::characteristicDegree(mode);
    for (const theory::ScaleNote &note : scaleForm(state.modeId, parent, rootOn, tuning)) {
        const int degree = theory::modeDegreeOf(note.parentDegree, mode);
        const theory::PitchClass pitch = tuning.pitchClassAt(note.position);
        SlotNote slotNote{note.position,
                          QString::number(degree),
                          keyLabel(pitch),
                          DotKind::Scale,
                          degree == 1,
                          scaleDegreeColor(degree)};
        slotNote.scaleDegree = degree;
        slotNote.isAvoid = avoid[static_cast<std::size_t>(degree)];
        slotNote.isCharacteristic = degree == characteristic;
        slot.notes.push_back(slotNote);
    }
    return {slot};
}

theory::PickStroke startStroke(const routine::RoutineState &state)
{
    return option(state, "start", "down") == QStringLiteral("up") ? theory::PickStroke::Up : theory::PickStroke::Down;
}

struct StringPair {
    int low = 5; // the lower-pitched string
    int high = 4;
};

/// "54" = strings 5 and 4, "64" = 6 and 4 (one skipped); anything unusable falls back to 5 and 4.
StringPair pairOf(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const QString value = option(state, "pair", "54");
    const StringPair pair{value.left(1).toInt(), value.mid(1, 1).toInt()};
    const bool usable = pair.high >= 1 && pair.high < pair.low && pair.low <= tuning.stringCount();
    return usable ? pair : StringPair{};
}

theory::StringSet rollStrings(const routine::RoutineState &state)
{
    const QString value = option(state, "set", "234");
    if (value == QStringLiteral("123")) {
        return theory::StringSet::Strings123;
    }
    if (value == QStringLiteral("345")) {
        return theory::StringSet::Strings345;
    }
    return value == QStringLiteral("456") ? theory::StringSet::Strings456 : theory::StringSet::Strings234;
}

theory::TwoStringOptions twoStringOptions(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const auto count = [&state](const char *name, int fallback) {
        const QString value = option(state, name, "");
        return value.toInt() == 0 ? fallback // "same", or nothing stored
                                  : std::clamp(value.toInt(), theory::rudimentMinNotes, theory::rudimentMaxNotes);
    };
    const StringPair pair = pairOf(state, tuning);
    theory::TwoStringOptions options{pair.low, pair.high, count("notes", theory::rudimentMinNotes)};
    options.highCount = count("notes_high", options.lowCount);
    const QString way = option(state, "way", "up");
    if (way != QStringLiteral("up")) {
        options.way = way == QStringLiteral("down") ? theory::PickingWay::Down : theory::PickingWay::Both;
    }
    options.start = startStroke(state);
    return options;
}

/// "63" = strings 6 down to 3, four strings; anything that is not three or more strings of this tuning falls back
/// to 6..4.
theory::MultiStringOptions multiStringOptions(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const QString span = option(state, "span", "64");
    theory::MultiStringOptions options{span.left(1).toInt(), span.mid(1, 1).toInt()};
    const bool usable = options.highString >= 1 && options.lowString <= tuning.stringCount()
        && options.lowString - options.highString + 1 >= theory::multiMinStrings;
    if (!usable) {
        options.lowString = 6;
        options.highString = 4;
    }
    options.count = std::clamp(option(state, "per", "1").toInt(), theory::rudimentMinNotes, theory::rudimentMaxNotes);
    options.skip = option(state, "skip", "off") == QStringLiteral("on");
    const QString way = option(state, "way", "up");
    if (way != QStringLiteral("up")) {
        options.way = way == QStringLiteral("down") ? theory::PickingWay::Down : theory::PickingWay::Both;
    }
    options.start = startStroke(state);
    return options;
}

/// The mode's pattern (rudiment.md sections 5, 15 and 17): two strings, three to six strings, a three-string roll
/// or a pedal.
theory::RudimentPattern rudimentPattern(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const theory::PickStroke start = startStroke(state);
    if (state.modeId == "multi-string") {
        return theory::multiStringPattern(state.currentKey, multiStringOptions(state, tuning), tuning);
    }
    if (state.modeId == "three-string") {
        const bool backward = option(state, "roll", "forward") == QStringLiteral("backward");
        return theory::rollPattern(state.currentKey, {rollStrings(state), backward, start}, tuning);
    }
    if (state.modeId == "pedal-tone") {
        const StringPair pair = pairOf(state, tuning);
        const bool holdLow = option(state, "hold", "low") != QStringLiteral("high");
        const int moves = std::clamp(option(state, "moves", "2").toInt(), theory::pedalMinMoves, theory::pedalMaxMoves);
        return theory::pedalPattern(state.currentKey, {pair.low, pair.high, holdLow, moves, start}, tuning);
    }
    return theory::twoStringPattern(state.currentKey, twoStringOptions(state, tuning), tuning);
}

/// Module 05: one slot, the picking pattern in the key's major scale with its strokes. The dots are the pattern's
/// positions once each. No note is the "root" here: the root display option must not thin a picking pattern.
std::vector<Slot> rudimentSlots(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const theory::RudimentPattern pattern = rudimentPattern(state, tuning);
    Slot slot;
    slot.name = keyLabel(state.currentKey) + QStringLiteral(" 메이저");
    slot.chordColor = Token::ChordTonicColor;
    slot.isScaleRun = true;
    slot.crossing = theory::crossingOf(pattern);
    for (const theory::RudimentNote &note : pattern) {
        slot.pattern.push_back(note.position);
        slot.pickStrokes.push_back(note.stroke);
        if (std::ranges::find(slot.notes, note.position, &SlotNote::position) != slot.notes.end()) {
            continue; // a pedal note or the way back: one dot per position
        }
        SlotNote slotNote{note.position,
                          QString::number(note.parentDegree),
                          keyLabel(tuning.pitchClassAt(note.position)),
                          DotKind::Scale,
                          false,
                          scaleDegreeColor(note.parentDegree)};
        slotNote.scaleDegree = note.parentDegree;
        slot.notes.push_back(slotNote);
    }
    return {slot};
}

template<typename Enum>
Enum lookup(const QString &value, const std::map<QString, Enum> &table, Enum fallback)
{
    const auto it = table.find(value);
    return it == table.end() ? fallback : it->second;
}

theory::ClosedCycleOptions closedOptions(const routine::RoutineState &state)
{
    static const std::map<QString, theory::StringSet> stringSets{
        {QStringLiteral("234"), theory::StringSet::Strings234},
        {QStringLiteral("345"), theory::StringSet::Strings345},
        {QStringLiteral("456"), theory::StringSet::Strings456}};
    static const std::map<QString, theory::Inversion> inversions{{QStringLiteral("root"), theory::Inversion::Root},
                                                                 {QStringLiteral("1st"), theory::Inversion::First},
                                                                 {QStringLiteral("2nd"), theory::Inversion::Second}};
    static const std::map<QString, theory::TriadCycle> cycles{{QStringLiteral("3-6"), theory::TriadCycle::Thirds},
                                                              {QStringLiteral("4-5"), theory::TriadCycle::Fourths}};
    theory::ClosedCycleOptions options;
    options.strings = lookup(option(state, "strings", "123"), stringSets, theory::StringSet::Strings123);
    options.inversion = lookup(option(state, "inversion", "auto"), inversions, theory::Inversion::Auto);
    options.cycle = lookup(option(state, "cycle", "2-7"), cycles, theory::TriadCycle::Seconds);
    options.direction =
        option(state, "direction", "up") == QStringLiteral("down") ? theory::Direction::Down : theory::Direction::Up;
    return options;
}

std::vector<Slot> triadSlots(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    const theory::ClosedCycleOptions options = closedOptions(state);
    const theory::TriadSequence sequence = state.modeId == "open"
        ? theory::openTriadCycle(state.currentKey, options.cycle, options.direction, tuning)
        : theory::closedTriadCycle(state.currentKey, options, tuning);
    std::vector<Slot> slotList;
    for (const theory::TriadVoicing &triad : sequence) {
        Slot slot;
        slot.name = chordLabel(theory::chordName(triad.rootPitchClass, triad.quality));
        slot.roman = romanOf(triad.degree, triad.quality);
        slot.chordColor = chordColorForDegree(triad.degree);
        for (const theory::StringFret &position : triad.notes) {
            slot.notes.push_back(chordNote(position, triad.rootPitchClass, triad.quality, DotKind::Shell, tuning));
        }
        slotList.push_back(std::move(slot));
    }
    return slotList;
}

} // namespace

namespace
{

/// A lick's dot: the degree above the tonic as a player says it ("♭3"), coloured by the scale degree it sits on.
SlotNote lickNote(theory::StringFret position, theory::PitchClass pitch, theory::PitchClass tonic)
{
    constexpr std::array<const char *, 12> names{"1", "♭2", "2", "♭3", "3", "4", "♯4", "5", "♭6", "6", "♭7", "7"};
    constexpr std::array<int, 12> degrees{1, 2, 2, 3, 3, 4, 4, 5, 6, 6, 7, 7};
    const auto above = static_cast<std::size_t>(theory::wrapPitchClass(pitch - tonic));
    SlotNote note{position,
                  QString::fromUtf8(names[above]),
                  keyLabel(pitch),
                  DotKind::Scale,
                  false,
                  scaleDegreeColor(degrees[above])};
    note.scaleDegree = degrees[above];
    return note;
}

/// The beat's positions the slot does not show yet: a position the phrase comes back to is one dot.
void addLickBeat(Slot &slot, const model::Beat &beat, const theory::Tuning &tuning, theory::PitchClass tonic)
{
    for (const model::Note &note : beat.notes) {
        const theory::StringFret position{note.string, note.fret};
        if (std::ranges::find(slot.notes, position, &SlotNote::position) == slot.notes.end()) {
            slot.notes.push_back(lickNote(position, tuning.pitchClassAt(position), tonic));
        }
    }
}

} // namespace

std::vector<Slot> lickSlots(const model::Score &score, const QString &name, theory::PitchClass tonic)
{
    std::vector<Slot> bars;
    if (score.tracks.empty()) {
        return bars;
    }
    const theory::Tuning &tuning = score.tracks.front().tuning;
    bars.reserve(score.measures.size());
    for (const model::Measure &measure : score.measures) {
        Slot slot;
        slot.name = name;
        slot.chordColor = Token::ChordTonicColor;
        slot.isScaleRun = true; // played note by note: the note sounding is lit, the rest dashed
        for (const model::Beat &beat : measure.beats) {
            addLickBeat(slot, beat, tuning, tonic);
        }
        bars.push_back(std::move(slot));
    }
    return bars;
}

/// Two functions (user 2026-12-15, sample A of docs/ui/mockups/routine-function-colors.html; the lecture quoted in
/// docs/spec/routine-tips.md section 9): a diatonic chord without the key's 4th degree among its notes is tonic
/// (I, iii, vi), one with it is non-tonic (ii, IV, V, vii). Until then each of the seven chords had a colour of its
/// own, which told chords apart but said nothing.
theme::Token chordColorForDegree(int degree)
{
    constexpr std::array<bool, theory::degreesPerScale> tonic{true, false, true, false, false, true, false};
    return tonic[theory::degreeIndex(degree)] ? Token::ChordTonicColor : Token::ChordNontonicColor;
}

std::vector<Slot> buildSlots(const routine::RoutineState &state, const theory::Tuning &tuning)
{
    if (state.moduleId == "01") {
        return scaleSlots(state, tuning);
    }
    if (state.moduleId == "02") {
        return state.modeId == "secondary-dominant" ? secondaryDominantSlots(state, tuning) : shellSlots(state, tuning);
    }
    if (state.moduleId == "03") {
        return triadSlots(state, tuning);
    }
    if (state.moduleId == "05") {
        return rudimentSlots(state, tuning);
    }
    return {};
}

RootDisplay rootDisplayOf(const QString &settingValue)
{
    if (settingValue == QStringLiteral("hide")) {
        return RootDisplay::Hide;
    }
    return settingValue == QStringLiteral("only") ? RootDisplay::Only : RootDisplay::Show;
}

bool noteShown(const SlotNote &note, RootDisplay display)
{
    switch (display) {
    case RootDisplay::Hide:
        return !note.isRoot;
    case RootDisplay::Only:
        return note.isRoot;
    case RootDisplay::Show:
        return true;
    }
    return true;
}

} // namespace cc::ui
