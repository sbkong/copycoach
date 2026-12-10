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
std::vector<ScaleNote>
stringNotes(const std::vector<ScaleNote> &form, PitchClass major, int string, int count, const Tuning &tuning)
{
    std::vector<ScaleNote> notes;
    std::ranges::copy_if(form, std::back_inserter(notes), [string](const ScaleNote &note) {
        return note.position.string == string;
    });
    std::ranges::sort(notes, {}, [](const ScaleNote &note) {
        return note.position.fret;
    });
    const auto wanted = static_cast<std::size_t>(count);
    if (notes.size() > wanted) {
        notes.resize(wanted);
    }
    int fret = notes.empty() ? 0 : notes.back().position.fret + 1;
    for (; notes.size() < wanted; ++fret) { // a scale note comes at least every two frets: this ends
        const StringFret position{string, fret};
        if (const auto degree = majorDegreeOf(major, tuning.pitchClassAt(position))) {
            notes.push_back(ScaleNote{position, *degree, ScaleGroup::Root});
        }
    }
    return notes;
}

/// The stroke of the pass's note `index`: alternating from `start`.
PickStroke strokeAt(std::size_t index, PickStroke start)
{
    return index % 2 == 0 ? start : opposite(start);
}

StringCrossing crossingKind(PickStroke onLowString, PickStroke onHighString)
{
    return onLowString == PickStroke::Down && onHighString == PickStroke::Up ? StringCrossing::Outside
                                                                             : StringCrossing::Inside;
}

} // namespace

std::vector<RudimentNote>
twoStringPattern(PitchClass major, int lowString, int notesPerString, PickStroke start, const Tuning &tuning)
{
    assert(lowString >= 2 && lowString <= tuning.stringCount());
    assert(notesPerString >= rudimentMinNotes && notesPerString <= rudimentMaxNotes);
    assert(start != PickStroke::None);
    const std::vector<ScaleNote> form = verticalMajorForm(major, RootString::Five, tuning);
    std::vector<RudimentNote> pattern;
    for (const int string : {lowString, lowString - 1}) {
        for (const ScaleNote &note : stringNotes(form, major, string, notesPerString, tuning)) {
            pattern.push_back(RudimentNote{note.position, note.parentDegree, strokeAt(pattern.size(), start)});
        }
    }
    return pattern;
}

StringCrossing crossingOf(int notesPerString, PickStroke start)
{
    assert(notesPerString >= rudimentMinNotes && start != PickStroke::None);
    const auto count = static_cast<std::size_t>(notesPerString);
    // going up: the low string's last note, then the high string's first; coming back: the high string's last
    // note, then the low string's first of the next pass (index 0 again: the pass is 2 * count long, even)
    const StringCrossing up = crossingKind(strokeAt(count - 1, start), strokeAt(count, start));
    const StringCrossing back = crossingKind(strokeAt(0, start), strokeAt((2 * count) - 1, start));
    return up == back ? up : StringCrossing::Mixed;
}

} // namespace cc::theory
