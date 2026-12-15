// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/lick.h"

#include "core/io/limits.h"
#include "core/theory/keyfinder.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <ranges>
#include <tuple>
#include <utility>

namespace cc::routine
{

namespace
{

constexpr std::size_t lickTrack = 0; // the first track is the lick; a backing part in the file is left behind

bool hasNotes(const model::Measure &measure)
{
    return std::ranges::any_of(measure.beats, [](const model::Beat &beat) {
        return beat.track == lickTrack && !beat.rest;
    });
}

std::string trimmed(const std::string &text)
{
    const auto isSpace = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r';
    };
    const auto first = std::ranges::find_if_not(text, isSpace);
    const auto last = std::ranges::find_if_not(std::views::reverse(text), isSpace).base();
    return first < last ? std::string(first, last) : std::string();
}

struct Run {
    std::size_t first = 0;
    std::size_t last = 0; // inclusive
};

std::vector<Run> runsOf(const model::Score &score)
{
    std::vector<Run> runs;
    for (std::size_t m = 0; m < score.measures.size(); ++m) {
        if (!hasNotes(score.measures[m])) {
            continue;
        }
        if (!runs.empty() && runs.back().last + 1 == m) {
            runs.back().last = m;
        } else {
            runs.push_back(Run{m, m});
        }
    }
    return runs;
}

/// The bars of a run as a score of their own: the meter, key, tempo and swing in force at its first bar become the
/// score's, and only the lick's track comes along.
model::Score scoreOf(const model::Score &whole, const Run &run)
{
    model::Score score;
    score.tracks = {whole.tracks.at(lickTrack)};
    score.initialTimeSig = whole.timeSigAt(run.first);
    score.initialKeySig = whole.keySigAt(run.first);
    score.initialTempoBpm = whole.tempoAt(run.first);
    score.initialSwingRatio = whole.swingAt(run.first);
    for (std::size_t m = run.first; m <= run.last; ++m) {
        model::Measure measure = whole.measures[m];
        std::erase_if(measure.beats, [](const model::Beat &beat) {
            return beat.track != lickTrack;
        });
        if (m == run.first) { // what changed here is the lick's starting state now
            measure.timeSig.reset();
            measure.keySig.reset();
            measure.tempoBpm.reset();
            measure.swingRatio.reset();
        }
        score.measures.push_back(std::move(measure));
    }
    return score;
}

/// The free text standing at the run's first bar (a lesson file labels its phrases there), if any.
std::string labelAt(const score::ScoreImport &imported, std::size_t measure)
{
    for (const score::ImportedText &text : imported.texts) {
        if (text.measure == measure && !trimmed(text.text).empty()) {
            return trimmed(text.text);
        }
    }
    return {};
}

int offBoardIn(const model::Beat &beat, int shift)
{
    return static_cast<int>(std::ranges::count_if(beat.notes, [shift](const model::Note &note) {
        return note.fret + shift < 0 || note.fret + shift > maxLickFret;
    }));
}

/// Notes of the shifted lick that would leave the board.
int offBoard(const model::Score &score, int shift)
{
    int count = 0;
    for (const model::Measure &measure : score.measures) {
        for (const model::Beat &beat : measure.beats) {
            count += offBoardIn(beat, shift);
        }
    }
    return count;
}

/// How long each pitch class sounds in the score, in ticks: what the key is estimated from.
std::array<double, 12> pitchWeights(const model::Score &score)
{
    std::array<double, 12> weights{};
    const theory::Tuning &tuning = score.tracks.front().tuning;
    const auto addBeat = [&](const model::Beat &beat) {
        for (const model::Note &note : beat.notes) {
            const theory::PitchClass pitchClass = tuning.pitchClassAt({note.string, note.fret});
            weights[static_cast<std::size_t>(pitchClass)] += static_cast<double>(beat.ticks());
        }
    };
    for (const model::Measure &measure : score.measures) {
        std::ranges::for_each(measure.beats, addBeat);
    }
    return weights;
}

/// Another place for a pitch that left the board on its own string: the lowest fret on a string the beat does not
/// use yet. nullopt when there is none.
std::optional<model::Note>
replaced(const model::Note &note, theory::Midi pitch, const model::Beat &beat, const theory::Tuning &tuning)
{
    std::optional<model::Note> best;
    for (int string = 1; string <= tuning.stringCount(); ++string) {
        const int fret = pitch - tuning.pitchAt({string, 0});
        const bool taken = std::ranges::any_of(beat.notes, [&](const model::Note &other) {
            return &other != &note && other.string == string;
        });
        if (fret >= 0 && fret <= maxLickFret && !taken && (!best || fret < best->fret)) {
            best = model::Note{note.id, string, fret, false}; // a tie cannot follow a note to another string
        }
    }
    return best;
}

/// Moves the beat's notes; returns how many had no place left on the board at all and were dropped.
int shiftBeat(model::Beat &beat, int shift, const theory::Tuning &tuning)
{
    const std::size_t before = beat.notes.size();
    for (model::Note &note : beat.notes) {
        const int fret = note.fret + shift;
        if (fret >= 0 && fret <= maxLickFret) {
            note.fret = fret;
            continue;
        }
        const theory::Midi pitch = tuning.pitchAt({note.string, note.fret}) + shift;
        const std::optional<model::Note> moved = replaced(note, pitch, beat, tuning);
        note = moved.value_or(model::Note{note.id, 0, 0, false}); // string 0 marks a note with no place: dropped below
    }
    std::erase_if(beat.notes, [](const model::Note &note) {
        return note.string == 0;
    });
    beat.rest = beat.notes.empty();
    return static_cast<int>(before - beat.notes.size());
}

/// The score moved by `shift` frets, and what that cost.
struct Moved {
    model::Score score;
    int dropped = 0; // notes with no place on the board
    int refingered = 0; // notes that left their string
    int shift = 0;
};

Moved movedBy(const model::Score &original, int shift)
{
    Moved moved{original, 0, offBoard(original, shift), shift};
    const theory::Tuning tuning = original.tracks.front().tuning;
    for (model::Measure &measure : moved.score.measures) {
        for (model::Beat &beat : measure.beats) {
            moved.dropped += shiftBeat(beat, shift, tuning);
        }
    }
    return moved;
}

/// Of the three shifts that give the key: the one that loses no note, then the one that keeps the most notes on
/// their strings, then the smallest move (up before down).
Moved bestMove(const model::Score &original, int up)
{
    Moved best = movedBy(original, up);
    for (const int shift : {up - 12, up + 12}) {
        Moved other = movedBy(original, shift);
        const auto cost = [](const Moved &m) {
            return std::tuple(m.dropped, m.refingered, std::abs(m.shift));
        };
        if (cost(other) < cost(best)) {
            best = std::move(other);
        }
    }
    return best;
}

/// A note name at `at`: the letter with one sharp or flat. nullopt when the text does not have one there.
std::optional<std::size_t> noteNameLength(const std::string &text, std::size_t at)
{
    if (at >= text.size() || text[at] < 'A' || text[at] > 'G') {
        return std::nullopt;
    }
    const bool accidental = at + 1 < text.size() && (text[at + 1] == '#' || text[at + 1] == 'b');
    return accidental ? 2 : 1;
}

/// The note name at `at` moved by `semitones` (flat spelling); the position after it comes back in `at`.
std::string movedNoteName(const std::string &text, std::size_t &at, int semitones)
{
    const std::size_t length = noteNameLength(text, at).value_or(0);
    const std::string name = text.substr(at, length);
    at += length;
    const std::optional<theory::PitchClass> pitchClass = theory::parsePitchClass(name);
    return pitchClass ? std::string(theory::flatName(theory::transpose(*pitchClass, semitones))) : name;
}

/// Where the patterns of a rhythm page start: the bars with a text at their first tick, else every patternBars.
std::vector<std::size_t> patternStarts(const score::ScoreImport &imported)
{
    std::vector<std::size_t> starts;
    for (const score::ImportedText &text : imported.texts) {
        const bool marks =
            text.tick == 0 && text.measure < imported.score.measures.size() && !trimmed(text.text).empty();
        if (marks && std::ranges::find(starts, text.measure) == starts.end()) {
            starts.push_back(text.measure);
        }
    }
    std::ranges::sort(starts);
    if (starts.empty()) {
        for (std::size_t m = 0; m < imported.score.measures.size(); m += patternBars) {
            starts.push_back(m);
        }
    }
    return starts;
}

} // namespace

int fifthsOfMajor(theory::PitchClass tonic)
{
    constexpr std::array<int, 12> fifths{0, -5, 2, -3, 4, -1, -6, 1, -4, 3, -2, 5}; // C Db D Eb E F Gb G Ab A Bb B
    return fifths[static_cast<std::size_t>(tonic)];
}

std::vector<Lick> splitPatterns(const score::ScoreImport &imported, const std::string &fallbackTitle)
{
    std::vector<Lick> patterns;
    if (imported.score.tracks.empty()) {
        return patterns;
    }
    const std::vector<std::size_t> starts = patternStarts(imported);
    const std::string title = trimmed(imported.title).empty() ? fallbackTitle : trimmed(imported.title);
    for (std::size_t i = 0; i < starts.size() && patterns.size() < io::maxListItems; ++i) {
        const std::size_t end = i + 1 < starts.size() ? starts[i + 1] : imported.score.measures.size();
        const Run run{starts[i], end - 1};
        Lick pattern;
        pattern.score = scoreOf(imported.score, run);
        const bool sounds = std::ranges::any_of(pattern.score.measures, hasNotes);
        if (!sounds) {
            continue; // bars of rest only: padding at the end of a page, not a pattern
        }
        pattern.name = labelAt(imported, run.first);
        if (pattern.name.empty()) {
            pattern.name = std::to_string(i + 1);
        }
        pattern.name = pattern.name.substr(0, io::maxNameBytes);
        pattern.genre = title.substr(0, io::maxNameBytes);
        pattern.key = LickKey{0, false, false};
        patterns.push_back(std::move(pattern));
    }
    return patterns;
}

namespace
{

std::vector<Lick> splitLicksOf(const score::ScoreImport &imported, const std::string &fallbackTitle)
{
    std::vector<Lick> licks;
    if (imported.score.tracks.empty()) {
        return licks;
    }
    const std::vector<Run> runs = runsOf(imported.score);
    const std::string title = trimmed(imported.title).empty() ? fallbackTitle : trimmed(imported.title);
    for (std::size_t i = 0; i < runs.size() && licks.size() < io::maxListItems; ++i) {
        Lick lick;
        lick.score = scoreOf(imported.score, runs[i]);
        lick.name = labelAt(imported, runs[i].first);
        if (lick.name.empty()) {
            lick.name = runs.size() > 1 ? title + " " + std::to_string(i + 1) : title;
        }
        lick.name = lick.name.substr(0, io::maxNameBytes);
        lick.key = keyOfLick(lick.score);
        licks.push_back(std::move(lick));
    }
    return licks;
}

} // namespace

std::vector<Lick> splitLicks(const score::ScoreImport &imported, const std::string &fallbackTitle)
{
    return splitLicksOf(imported, fallbackTitle);
}

LickKey keyOfLick(const model::Score &score)
{
    const model::KeySignature written = score.initialKeySig;
    if (written.fifths != 0 || written.minor) { // a key the file set; C major is also what "never set" looks like
        const int major = theory::wrapPitchClass(written.fifths * 7);
        const int tonic = written.minor ? theory::wrapPitchClass(major + 9) : major;
        return LickKey{static_cast<theory::PitchClass>(tonic), written.minor, false};
    }
    if (score.tracks.empty()) {
        return LickKey{};
    }
    const theory::KeyEstimate estimate = theory::estimateKey(pitchWeights(score));
    return LickKey{estimate.tonic, estimate.minor, true};
}

model::Score transposedLick(const Lick &lick, theory::PitchClass tonic)
{
    if (lick.score.tracks.empty()) {
        return lick.score;
    }
    const int up = theory::wrapPitchClass(tonic - lick.key.tonic);
    model::Score score = bestMove(lick.score, up).score;
    for (model::Measure &measure : score.measures) {
        for (model::ChordSymbol &chord : measure.chords) {
            chord.text = transposedChordName(chord.text, up);
        }
        measure.keySig.reset(); // a short phrase: one key, the one being practised
    }
    const theory::PitchClass major = lick.key.minor ? theory::transpose(tonic, 3) : tonic;
    score.initialKeySig = model::KeySignature{fifthsOfMajor(major), lick.key.minor};
    return score;
}

std::string transposedChordName(const std::string &name, int semitones)
{
    if (!noteNameLength(name, 0)) {
        return name;
    }
    std::size_t at = 0;
    std::string out = movedNoteName(name, at, semitones);
    const std::size_t slash = name.find('/', at);
    if (slash == std::string::npos || !noteNameLength(name, slash + 1)) {
        return out + name.substr(at);
    }
    out += name.substr(at, slash + 1 - at);
    at = slash + 1;
    out += movedNoteName(name, at, semitones);
    return out + name.substr(at);
}

} // namespace cc::routine
