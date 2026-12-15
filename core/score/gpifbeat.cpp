// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/io/limits.h"
#include "core/score/gpifcontext.h"
#include "core/score/musicxmlcontext.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <string_view>

// <Voice> -> <Beat> -> <Note> of a GPIF document into model::Beat / model::Note. A beat's length comes from the
// <Rhythm> it points at; a grace beat has no time of its own and is counted, not read.
namespace cc::score::detail
{

namespace
{

constexpr int maxTupletPart = 64;

model::Dur durOf(GpifReader &reader, std::string_view value)
{
    constexpr std::array<std::pair<std::string_view, model::Dur>, 7> names{{{"Whole", model::Dur::Whole},
                                                                            {"Half", model::Dur::Half},
                                                                            {"Quarter", model::Dur::Quarter},
                                                                            {"Eighth", model::Dur::Eighth},
                                                                            {"16th", model::Dur::Sixteenth},
                                                                            {"32nd", model::Dur::ThirtySecond},
                                                                            {"64th", model::Dur::SixtyFourth}}};
    for (const auto &[name, dur] : names) {
        if (name == value) {
            return dur;
        }
    }
    reader.warn("note value \"" + std::string(value) + "\" read as a 64th");
    return model::Dur::SixtyFourth;
}

/// The beat's note value, dots and tuplet from the <Rhythm> it refers to; nullopt when the reference is broken.
std::optional<model::Beat> timedBeat(GpifReader &reader, const pugi::xml_node &beat)
{
    const auto rhythm = reader.rhythms.find(beat.child("Rhythm").attribute("ref").as_int(-1));
    if (rhythm == reader.rhythms.end()) {
        return std::nullopt;
    }
    model::Beat out;
    out.id = reader.ids->next();
    out.dur = durOf(reader, rhythm->second.child("NoteValue").text().as_string());
    out.dots = std::clamp(rhythm->second.child("AugmentationDot").attribute("count").as_int(0), 0, 2);
    const pugi::xml_node tuplet = rhythm->second.child("PrimaryTuplet");
    const int num = tuplet.attribute("num").as_int(0);
    const int den = tuplet.attribute("den").as_int(0);
    if (num >= 1 && den >= 1 && num <= maxTupletPart && den <= maxTupletPart) {
        out.tuplet = model::Tuplet{num, den};
    }
    return out;
}

/// String and fret as written. GPIF counts strings from the lowest (0), the model from the highest (1). A position
/// the tuning cannot hold falls back to the lowest fret that sounds the note's MIDI number.
std::optional<theory::StringFret> positionOf(const pugi::xml_node &properties, const theory::Tuning &tuning)
{
    const pugi::xml_node string = propertyOf(properties, "String").child("String");
    const pugi::xml_node fret = propertyOf(properties, "Fret").child("Fret");
    if (!string.empty() && !fret.empty()) {
        const theory::StringFret written{tuning.stringCount() - string.text().as_int(-1), fret.text().as_int(-1)};
        if (written.string >= 1 && written.string <= tuning.stringCount() && written.fret >= 0
            && written.fret <= maxFret) {
            return written;
        }
    }
    const pugi::xml_node midi = propertyOf(properties, "Midi").child("Number");
    return midi.empty() ? std::nullopt : positionFor(midi.text().as_int(0), tuning);
}

// <Accent> bits Guitar Pro writes on a note: 1 = staccato (seen in a Guitar Pro 8 file, 2026-12-15); 8 = accent is
// from the format as third-party readers describe it, not yet seen in a file of ours.
constexpr unsigned gpStaccatoBit = 1U;
constexpr unsigned gpAccentBit = 8U;

void readNote(GpifReader &reader, model::Beat &beat, std::size_t measureIndex, const pugi::xml_node &note)
{
    const pugi::xml_node properties = note.child("Properties");
    const theory::Tuning &tuning = reader.out.score.tracks[beat.track].tuning;
    const std::optional<theory::StringFret> position = positionOf(properties, tuning);
    if (!position) {
        reader.warn("measure " + std::to_string(measureIndex + 1) + ": a note without a playable position, dropped");
        return;
    }
    if (std::ranges::find(beat.notes, position->string, &model::Note::string) != beat.notes.end()) {
        reader.warn("measure " + std::to_string(measureIndex + 1) + ": two notes on one string, the second dropped");
        return;
    }
    if (!propertyOf(properties, "Muted").empty()) {
        ++reader.mutedNotes;
    }
    const bool tied = note.child("Tie").attribute("origin").as_bool(false);
    beat.notes.push_back(model::Note{reader.ids->next(), position->string, position->fret, tied});
    // <Accent> is a set of bits; a mark on any note of the beat is the beat's (the model keeps them per beat)
    const unsigned marks = note.child("Accent").text().as_uint(0);
    beat.staccato = beat.staccato || (marks & gpStaccatoBit) != 0U;
    beat.accent = beat.accent || (marks & gpAccentBit) != 0U;
}

/// The chord name a beat points at (<Chord>id</Chord> into the track's diagram collection), once per tick.
void readChord(GpifReader &reader, const model::Beat &beat, std::size_t measureIndex, const pugi::xml_node &node)
{
    const pugi::xml_node chord = node.child("Chord");
    if (chord.empty()) {
        return;
    }
    const auto &names = reader.chordNames[beat.track];
    const auto name = names.find(chord.text().as_int(-1));
    auto &chords = reader.measureAt(measureIndex).chords;
    const auto at = std::ranges::find_if(chords, [&beat](const model::ChordSymbol &symbol) {
        return symbol.tick >= beat.tick;
    });
    const bool taken = at != chords.end() && at->tick == beat.tick;
    if (name == names.end() || name->second.empty() || taken || chords.size() >= io::maxChordsPerMeasure) {
        return;
    }
    chords.insert(at, model::ChordSymbol{reader.ids->next(), beat.tick, name->second});
}

void readFreeText(GpifReader &reader, const model::Beat &beat, std::size_t measureIndex, const pugi::xml_node &node)
{
    const std::string text = node.child("FreeText").text().as_string();
    if (!text.empty() && text.size() <= io::maxNameBytes) {
        reader.out.texts.push_back({measureIndex, beat.tick, text});
    }
}

/// One beat at `tick`; returns the ticks it takes (0 for a grace beat or a broken one).
model::Tick readBeat(GpifReader &reader, const model::Beat &where, std::size_t measureIndex, const pugi::xml_node &node)
{
    if (!node.child("GraceNotes").empty()) {
        ++reader.graceBeats;
        return 0;
    }
    std::optional<model::Beat> beat = timedBeat(reader, node);
    model::Measure &measure = reader.measureAt(measureIndex);
    if (!beat || measure.beats.size() >= io::maxBeatsPerMeasure) {
        return 0;
    }
    beat->track = where.track;
    beat->voice = where.voice;
    beat->tick = where.tick;
    for (const int id : intsOf(node.child("Notes").text().as_string())) {
        const auto note = reader.notes.find(id);
        if (note != reader.notes.end() && beat->notes.size() < io::maxNotesPerBeat) {
            readNote(reader, *beat, measureIndex, note->second);
        }
    }
    beat->rest = beat->notes.empty();
    readChord(reader, *beat, measureIndex, node);
    readFreeText(reader, *beat, measureIndex, node);
    const model::Tick ticks = beat->ticks();
    measure.beats.push_back(std::move(*beat));
    return ticks;
}

} // namespace

void readVoice(GpifReader &reader, std::size_t measureIndex, std::size_t track, int voice, const pugi::xml_node &node)
{
    model::Beat cursor;
    cursor.track = track;
    cursor.voice = voice;
    for (const int id : intsOf(node.child("Beats").text().as_string())) {
        const auto beat = reader.beats.find(id);
        if (beat != reader.beats.end()) {
            cursor.tick += readBeat(reader, cursor, measureIndex, beat->second);
        }
    }
    if (cursor.tick > model::measureTicks(reader.time)) {
        reader.warn("measure " + std::to_string(measureIndex + 1) + ": voice " + std::to_string(voice)
                    + " is longer than the meter");
    }
}

} // namespace cc::score::detail
