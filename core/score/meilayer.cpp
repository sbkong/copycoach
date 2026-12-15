// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/score/meicontext.h"
#include "core/theory/pitch.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string_view>

// Layers of one staff: beats grouped into tuplets and beams, written as notes / chords / rests on the notation
// staff and as tabGrp on the TAB staff. Ties are collected for the measure to append after its staves.
namespace cc::score::detail
{

namespace
{

constexpr std::array<char, 7> letters{'c', 'd', 'e', 'f', 'g', 'a', 'b'};
constexpr std::array<int, 7> naturalPitchClasses{0, 2, 4, 5, 7, 9, 11};
constexpr std::string_view sharpOrder = "fcgdaeb"; // letters sharpened as fifths grow
constexpr std::string_view flatOrder = "beadgcf";

/// What the key signature does to a letter: 's', 'f' or 0.
char keyAlteration(char letter, const model::KeySignature &key)
{
    if (key.fifths > 0 && sharpOrder.substr(0, static_cast<std::size_t>(key.fifths)).contains(letter)) {
        return 's';
    }
    if (key.fifths < 0 && flatOrder.substr(0, static_cast<std::size_t>(-key.fifths)).contains(letter)) {
        return 'f';
    }
    return 0;
}

std::size_t letterIndexOf(int pitchClass)
{
    for (std::size_t i = 0; i < naturalPitchClasses.size(); ++i) {
        if (naturalPitchClasses[i] == pitchClass) {
            return i;
        }
    }
    return 0;
}

} // namespace

/// Sharps in sharp keys, flats in flat keys (and in C), naturals shown only where the key alters the letter.
/// No bar memory: an accidental repeats within a measure, which Verovio draws as written.
Spelling spell(int midi, const model::KeySignature &key)
{
    const int pitchClass = theory::pitchClassOf(midi);
    Spelling s;
    s.octave = (midi / theory::semitonesPerOctave) - 1;
    const bool natural = std::ranges::find(naturalPitchClasses, pitchClass) != naturalPitchClasses.end();
    if (natural) {
        s.pname = letters[letterIndexOf(pitchClass)];
        const char alteration = keyAlteration(s.pname, key);
        s.accid = alteration == 0 ? "" : "n";
        return s;
    }
    const bool useSharp = key.fifths > 0;
    const int base = useSharp ? pitchClass - 1 : pitchClass + 1;
    s.pname = letters[letterIndexOf(theory::wrapPitchClass(base))];
    s.accid = useSharp ? "s" : "f";
    s.inKey = keyAlteration(s.pname, key) == s.accid[0];
    return s;
}

std::string meiDur(model::Dur dur)
{
    constexpr std::array<std::string_view, 7> names{"1", "2", "4", "8", "16", "32", "64"};
    return std::string(names[static_cast<std::size_t>(dur)]);
}

namespace
{

using Beats = std::vector<const model::Beat *>;

void setDuration(pugi::xml_node node, const model::Beat &beat)
{
    node.append_attribute("dur") = meiDur(beat.dur).c_str();
    if (beat.dots > 0) {
        node.append_attribute("dots") = beat.dots;
    }
    node.append_attribute("dur.ppq") = static_cast<long long>(beat.ticks());
}

void writeStaffNote(pugi::xml_node parent, const MeasureContext &ctx, const model::Note &note, std::size_t track)
{
    const theory::Tuning &tuning = ctx.score->tracks[track].tuning;
    const Spelling s = spell(tuning.pitchAt({note.string, note.fret}), ctx.key);
    pugi::xml_node n = parent.append_child("note");
    n.append_attribute("xml:id") = ("ns-" + note.id).c_str();
    n.append_attribute("pname") = std::string(1, s.pname).c_str();
    n.append_attribute("oct") = s.octave;
    if (!s.accid.empty()) {
        n.append_attribute(s.inKey ? "accid.ges" : "accid") = s.accid.c_str();
    }
}

/// The pick stroke as the bowing signs guitar notation borrows: dnbow = down, upbow = up (rudiment.md section 5).
void writePick(pugi::xml_node node, theory::PickStroke pick)
{
    if (pick != theory::PickStroke::None) {
        node.append_child("artic").append_attribute("artic") = pick == theory::PickStroke::Down ? "dnbow" : "upbow";
    }
}

/// Staccato and accent, on the notation staff only (the TAB carries no articulation, see writeTabBeat).
void writeMarks(pugi::xml_node node, const model::Beat &beat)
{
    if (beat.staccato) {
        node.append_child("artic").append_attribute("artic") = "stacc";
    }
    if (beat.accent) {
        node.append_child("artic").append_attribute("artic") = "acc";
    }
}

void writeStaffBeat(pugi::xml_node parent, const MeasureContext &ctx, const model::Beat &beat, std::size_t track)
{
    if (beat.rest) {
        pugi::xml_node rest = parent.append_child("rest");
        rest.append_attribute("xml:id") = ("bs-" + beat.id).c_str();
        setDuration(rest, beat);
        return;
    }
    if (beat.notes.size() == 1) {
        writeStaffNote(parent, ctx, beat.notes.front(), track);
        const pugi::xml_node note = parent.last_child();
        setDuration(note, beat);
        writePick(note, beat.pick);
        writeMarks(note, beat);
        return;
    }
    pugi::xml_node chord = parent.append_child("chord");
    chord.append_attribute("xml:id") = ("bs-" + beat.id).c_str();
    setDuration(chord, beat);
    writePick(chord, beat.pick);
    writeMarks(chord, beat);
    for (const model::Note &note : beat.notes) {
        writeStaffNote(chord, ctx, note, track);
    }
}

/// The beat of the same track and voice that sounds just before `beat`: earlier in the measure, else the last one
/// of the measure before. nullptr at the start of the score.
const model::Beat *previousBeatOfVoice(const MeasureContext &ctx, const model::Beat &beat)
{
    const auto &measures = ctx.score->measures;
    const auto sameVoice = [&beat](const model::Beat &other) {
        return other.track == beat.track && other.voice == beat.voice;
    };
    const model::Beat *previous = nullptr;
    for (const model::Beat &other : measures[ctx.measureIndex].beats) {
        if (sameVoice(other) && other.tick < beat.tick && (previous == nullptr || other.tick > previous->tick)) {
            previous = &other;
        }
    }
    if (previous != nullptr || ctx.measureIndex == 0) {
        return previous;
    }
    for (const model::Beat &other : measures[ctx.measureIndex - 1].beats) {
        if (sameVoice(other) && (previous == nullptr || other.tick > previous->tick)) {
            previous = &other;
        }
    }
    return previous;
}

/// True when the note only holds what the beat before started: that beat's note on the same string is tied to it.
bool tiedFromPrevious(const model::Beat *previous, const model::Note &note)
{
    if (previous == nullptr) {
        return false;
    }
    const auto from = std::ranges::find(previous->notes, note.string, &model::Note::string);
    return from != previous->notes.end() && from->tieToNext && from->fret == note.fret;
}

/// tabGrp with its duration symbol; a rest is the symbol alone (score-data-path.md section 4). Without rhythm
/// (MeiOptions::tabRhythm false) the notes carry no symbol; a rest keeps its own so it is not invisible.
/// A note tied from the beat before is not written again (user 2026-12-12: a tied 15 read "15 15", as if picked
/// twice): the group keeps its time and, with rhythm, its stem; the number stands once, where the note starts.
void writeTabBeat(pugi::xml_node parent, const MeasureContext &ctx, const model::Beat &beat, bool rhythm)
{
    pugi::xml_node group = parent.append_child("tabGrp");
    group.append_attribute("xml:id") = ("b-" + beat.id).c_str();
    setDuration(group, beat);
    if (rhythm || beat.rest) {
        group.append_child("tabDurSym");
    }
    const model::Beat *previous = previousBeatOfVoice(ctx, beat);
    for (const model::Note &note : beat.notes) {
        if (tiedFromPrevious(previous, note)) {
            continue;
        }
        pugi::xml_node n = group.append_child("note");
        n.append_attribute("xml:id") = ("n-" + note.id).c_str();
        n.append_attribute("tab.course") = note.string;
        n.append_attribute("tab.fret") = note.fret;
    }
    // no pick sign here: Verovio 6.3.0 ignores <artic> in a tabGrp and crashes on one inside a tab note (2026-12-10)
}

bool beamable(const model::Beat &beat)
{
    return !beat.rest && beat.dur >= model::Dur::Eighth;
}

/// Index of the last beat that beams together with beats[i]: beamable and in the same meter beat.
std::size_t beamRunEnd(std::span<const model::Beat *const> beats, std::size_t i, model::Tick beatTicks)
{
    std::size_t end = i;
    if (!beamable(*beats[i])) {
        return end;
    }
    const model::Tick group = beats[i]->tick / beatTicks;
    while (end + 1 < beats.size() && beamable(*beats[end + 1]) && beats[end + 1]->tick / beatTicks == group) {
        ++end;
    }
    return end;
}

/// The span notes beam inside: the meter's beat, and in compound time (3/8, 6/8, 9/8, 12/8) the dotted beat of
/// three eighths (until 2026-12-16 every eighth of a 6/8 bar stood alone with its own flag).
model::Tick beamTicks(const model::TimeSignature &meter)
{
    const model::Tick beat = model::baseTicks(model::beatDur(meter));
    const bool compound = meter.unit == 8 && meter.count % 3 == 0;
    return compound ? beat * 3 : beat;
}

/// Consecutive beamable beats inside one meter beat go under <beam>; everything else stands alone.
void writeBeamed(pugi::xml_node parent,
                 const MeasureContext &ctx,
                 std::span<const model::Beat *const> beats,
                 std::size_t track,
                 bool tab)
{
    const model::Tick beatTicks = beamTicks(ctx.meter);
    const bool rhythm = !tab || ctx.options->tabRhythm; // a TAB without stems has nothing to beam
    std::size_t i = 0;
    while (i < beats.size()) {
        const std::size_t end = rhythm ? beamRunEnd(beats, i, beatTicks) : i;
        const pugi::xml_node target = end > i ? parent.append_child("beam") : parent;
        for (std::size_t k = i; k <= end; ++k) {
            tab ? writeTabBeat(target, ctx, *beats[k], rhythm) : writeStaffBeat(target, ctx, *beats[k], track);
        }
        i = end + 1;
    }
}

bool sameTuplet(const model::Beat &a, const model::Beat &b)
{
    return a.tuplet && b.tuplet && a.tuplet->num == b.tuplet->num && a.tuplet->numbase == b.tuplet->numbase;
}

/// True when `next` continues the run `first` started: the same tuplet ratio, or neither in a tuplet.
bool sameRun(const model::Beat &first, const model::Beat &next)
{
    return first.tuplet ? sameTuplet(first, next) : !next.tuplet;
}

/// Where the tuplet group that starts at beats[i] ends, inside a run of the same ratio that reaches `runEnd`. The
/// model keeps the ratio per beat, not the groups, so a group is taken as complete once it holds `num` of its
/// shortest note value: three eighths of a triplet, a quarter and an eighth of one, six sixteenths of a sextuplet.
/// Three triplets in a row are then three brackets, not one long one (user 2026-12-12). A run that never completes
/// (cut off by the bar) stays one group.
std::size_t tupletGroupEnd(std::span<const model::Beat *const> beats, std::size_t i, std::size_t runEnd, int num)
{
    model::Tick written = 0; // as notated, before the ratio shortens it
    model::Tick unit = model::baseTicks(beats[i]->dur);
    for (std::size_t k = i; k <= runEnd; ++k) {
        written += model::durationTicks(beats[k]->dur, beats[k]->dots);
        unit = std::min(unit, model::baseTicks(beats[k]->dur));
        if (written == num * unit) {
            return k;
        }
    }
    return runEnd;
}

/// Beats sharing a tuplet ratio go under <tuplet> group by group, beamed inside it; a run of plain beats is beamed
/// as it stands (until 2026-12-10 each plain beat was passed alone, so eighths outside a tuplet never got a beam).
void writeLayerContent(pugi::xml_node layer, const MeasureContext &ctx, const Beats &beats, std::size_t track, bool tab)
{
    std::size_t i = 0;
    while (i < beats.size()) {
        std::size_t end = i;
        while (end + 1 < beats.size() && sameRun(*beats[i], *beats[end + 1])) {
            ++end;
        }
        if (const std::optional<model::Tuplet> ratio = beats[i]->tuplet) {
            end = tupletGroupEnd(beats, i, end, ratio->num);
        }
        pugi::xml_node target = layer;
        if (const std::optional<model::Tuplet> tuplet = beats[i]->tuplet) {
            target = layer.append_child("tuplet");
            target.append_attribute("num") = tuplet->num;
            target.append_attribute("numbase") = tuplet->numbase;
        }
        writeBeamed(target, ctx, std::span(beats).subspan(i, end - i + 1), track, tab);
        i = end + 1;
    }
}

/// The first beat of the voice after `after` in the measure, or any beat of the voice when `after` is null.
const model::Beat *firstBeatOfVoice(const model::Measure &measure, const model::Beat &like, const model::Beat *after)
{
    for (const model::Beat &beat : measure.beats) {
        if (beat.track == like.track && beat.voice == like.voice && (after == nullptr || beat.tick > after->tick)) {
            return &beat;
        }
    }
    return nullptr;
}

/// The note on the same string of the next beat in this voice (this measure, else the next one).
std::optional<std::string> tieEndId(const MeasureContext &ctx, const model::Beat &from, int string)
{
    const auto &measures = ctx.score->measures;
    const model::Beat *next = firstBeatOfVoice(measures[ctx.measureIndex], from, &from);
    if (next == nullptr && ctx.measureIndex + 1 < measures.size()) {
        next = firstBeatOfVoice(measures[ctx.measureIndex + 1], from, nullptr);
    }
    if (next == nullptr) {
        return std::nullopt;
    }
    const auto note = std::ranges::find(next->notes, string, &model::Note::string);
    if (note == next->notes.end()) {
        return std::nullopt;
    }
    return "ns-" + note->id;
}

void collectTiesOf(MeasureContext &ctx, const model::Beat &beat)
{
    for (const model::Note &note : beat.notes) {
        const auto end = note.tieToNext ? tieEndId(ctx, beat, note.string) : std::nullopt;
        if (end) {
            ctx.ties.emplace_back("ns-" + note.id, *end);
        }
    }
}

void collectTies(MeasureContext &ctx, const Beats &beats)
{
    for (const model::Beat *beat : beats) {
        collectTiesOf(ctx, *beat);
    }
}

Beats beatsOf(const MeasureContext &ctx, std::size_t track, int voice)
{
    Beats beats;
    for (const model::Beat &beat : ctx.score->measures[ctx.measureIndex].beats) {
        if (beat.track == track && beat.voice == voice) {
            beats.push_back(&beat);
        }
    }
    return beats;
}

} // namespace

void writeStaffLayers(MeasureContext &ctx, std::size_t track, int staffNumber, bool tab)
{
    pugi::xml_node staff = ctx.measureNode.append_child("staff");
    staff.append_attribute("n") = staffNumber;
    bool any = false;
    for (int voice = 1; voice <= 2; ++voice) {
        const Beats beats = beatsOf(ctx, track, voice);
        if (beats.empty()) {
            continue;
        }
        any = true;
        pugi::xml_node layer = staff.append_child("layer");
        layer.append_attribute("n") = voice;
        writeLayerContent(layer, ctx, beats, track, tab);
        if (!tab) {
            collectTies(ctx, beats);
        }
    }
    if (!any) {
        staff.append_child("layer").append_attribute("n") = 1;
        staff.first_child().append_child("mRest");
    }
}

} // namespace cc::score::detail
