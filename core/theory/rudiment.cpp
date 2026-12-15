// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/theory/rudiment.h"

#include "core/theory/chord.h"
#include "core/theory/scaleform.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <optional>

namespace cc::theory
{

namespace
{

struct Tone {
    StringFret position{1, 0};
    int parentDegree = 1;
};

std::optional<int> majorDegreeOf(PitchClass major, PitchClass pitchClass)
{
    for (int degree = 1; degree <= degreesPerScale; ++degree) {
        if (degreePitchClass(major, degree) == pitchClass) {
            return degree;
        }
    }
    return std::nullopt;
}

/// The position's notes on one string, low to high, cut or continued up the string to exactly `count`.
std::vector<Tone> stringTones(PitchClass major, int string, int count, const Tuning &tuning)
{
    std::vector<Tone> tones;
    for (const ScaleNote &note : verticalMajorForm(major, RootString::Five, tuning)) {
        if (note.position.string == string) {
            tones.push_back(Tone{note.position, note.parentDegree});
        }
    }
    std::ranges::sort(tones, {}, [](const Tone &tone) {
        return tone.position.fret;
    });
    const auto wanted = static_cast<std::size_t>(count);
    if (tones.size() > wanted) {
        tones.resize(wanted);
    }
    int fret = tones.empty() ? 0 : tones.back().position.fret + 1;
    for (; tones.size() < wanted; ++fret) { // a scale note comes at least every two frets: this ends
        const StringFret position{string, fret};
        if (const auto degree = majorDegreeOf(major, tuning.pitchClassAt(position))) {
            tones.push_back(Tone{position, *degree});
        }
    }
    return tones;
}

/// Strokes alternating from `start` over the sequence; an odd sequence is written twice so the pass loops with the
/// same strokes every time.
RudimentPattern withStrokes(const std::vector<Tone> &sequence, PickStroke start)
{
    assert(start != PickStroke::None);
    const std::size_t passes = sequence.size() % 2 == 0 ? 1 : 2;
    RudimentPattern pattern;
    pattern.reserve(sequence.size() * passes);
    for (std::size_t i = 0; i < sequence.size() * passes; ++i) {
        const Tone &tone = sequence[i % sequence.size()];
        pattern.push_back(RudimentNote{tone.position, tone.parentDegree, i % 2 == 0 ? start : opposite(start)});
    }
    return pattern;
}

/// Up, then back down: the two turning notes (the first and the last) are played once.
std::vector<Tone> thereAndBack(const std::vector<Tone> &up)
{
    std::vector<Tone> both = up;
    if (up.size() > 2) {
        std::copy(up.rbegin() + 1, up.rend() - 1, std::back_inserter(both));
    }
    return both;
}

} // namespace

RudimentPattern twoStringPattern(PitchClass major, const TwoStringOptions &options, const Tuning &tuning)
{
    assert(options.highString >= 1 && options.highString < options.lowString);
    assert(options.lowString <= tuning.stringCount());
    assert(std::min(options.lowCount, options.highCount) >= rudimentMinNotes);
    assert(std::max(options.lowCount, options.highCount) <= rudimentMaxNotes);
    std::vector<Tone> up = stringTones(major, options.lowString, options.lowCount, tuning);
    std::ranges::copy(stringTones(major, options.highString, options.highCount, tuning), std::back_inserter(up));
    if (options.way == PickingWay::Both) {
        return withStrokes(thereAndBack(up), options.start);
    }
    if (options.way == PickingWay::Down) {
        std::ranges::reverse(up);
    }
    return withStrokes(up, options.start);
}

namespace
{

/// The strings of a run in playing order, as steps above the lowest string (0 = the lowest).
std::vector<int> stringSteps(int strings, bool skip)
{
    std::vector<int> steps;
    if (!skip) {
        for (int step = 0; step < strings; ++step) {
            steps.push_back(step);
        }
        return steps;
    }
    std::vector<bool> played(static_cast<std::size_t>(strings), false);
    int unplayed = strings;
    int step = 0;
    bool jump = true; // the next move: up two, else back one
    while (step >= 0 && step < strings) {
        steps.push_back(step);
        if (!played[static_cast<std::size_t>(step)]) {
            played[static_cast<std::size_t>(step)] = true;
            --unplayed;
        }
        if (unplayed == 0) {
            break; // the highest string has sounded and none is left out
        }
        step += jump ? 2 : -1;
        jump = !jump;
    }
    return steps;
}

} // namespace

RudimentPattern multiStringPattern(PitchClass major, const MultiStringOptions &options, const Tuning &tuning)
{
    const int strings = options.lowString - options.highString + 1;
    assert(options.highString >= 1 && options.lowString <= tuning.stringCount());
    assert(strings >= multiMinStrings);
    assert(options.count >= rudimentMinNotes && options.count <= rudimentMaxNotes);
    std::vector<Tone> up;
    for (const int step : stringSteps(strings, options.skip)) {
        std::ranges::copy(stringTones(major, options.lowString - step, options.count, tuning), std::back_inserter(up));
    }
    if (options.way == PickingWay::Both) {
        return withStrokes(thereAndBack(up), options.start);
    }
    if (options.way == PickingWay::Down) {
        std::ranges::reverse(up);
    }
    return withStrokes(up, options.start);
}

RudimentPattern rollPattern(PitchClass major, const RollOptions &options, const Tuning &tuning)
{
    const ClosedCycleOptions voicing{options.strings, Inversion::Auto, TriadCycle::Seconds, Direction::Up};
    const TriadVoicing triad =
        closedTriadCycle(major, voicing, tuning).front(); // the key's I chord, lowest string first
    std::vector<Tone> roll;
    roll.reserve(triad.notes.size());
    for (const StringFret &position : triad.notes) {
        roll.push_back(Tone{position, majorDegreeOf(major, tuning.pitchClassAt(position)).value_or(1)});
    }
    if (options.backward) {
        std::swap(roll[1], roll[2]); // low, high, middle
    }
    return withStrokes(roll, options.start);
}

RudimentPattern pedalPattern(PitchClass major, const PedalOptions &options, const Tuning &tuning)
{
    assert(options.highString >= 1 && options.highString < options.lowString);
    assert(options.moves >= pedalMinMoves && options.moves <= pedalMaxMoves);
    const int heldString = options.holdLow ? options.lowString : options.highString;
    const int movingString = options.holdLow ? options.highString : options.lowString;
    const Tone pedal = stringTones(major, heldString, 1, tuning).front();
    std::vector<Tone> sequence;
    for (const Tone &moving : stringTones(major, movingString, options.moves, tuning)) {
        sequence.push_back(pedal);
        sequence.push_back(moving);
    }
    return withStrokes(sequence, options.start);
}

StringCrossing crossingOf(const RudimentPattern &pattern)
{
    bool outside = false;
    bool inside = false;
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        const RudimentNote &from = pattern[i];
        const RudimentNote &to = pattern[(i + 1) % pattern.size()]; // the loop point is a string change too
        if (from.position.string == to.position.string) {
            continue;
        }
        // the bigger string number is the lower-pitched string; strict alternation makes the two strokes differ
        const RudimentNote &lower = from.position.string > to.position.string ? from : to;
        if (lower.stroke == PickStroke::Down) {
            outside = true;
        } else {
            inside = true;
        }
    }
    if (outside == inside) {
        return StringCrossing::Mixed;
    }
    return outside ? StringCrossing::Outside : StringCrossing::Inside;
}

} // namespace cc::theory
