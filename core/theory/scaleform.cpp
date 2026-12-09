// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/theory/scaleform.h"

#include "core/theory/chord.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <optional>
#include <span>

namespace cc::theory
{

namespace
{

constexpr std::array<int, 3> sevenOneTwo{7, 1, 2};
constexpr std::array<int, 4> threeToSix{3, 4, 5, 6};

ScaleGroup groupOf(int parentDegree, bool threeNoteGroup)
{
    if (parentDegree == 1) {
        return ScaleGroup::Root;
    }
    return threeNoteGroup ? ScaleGroup::SevenOneTwo : ScaleGroup::ThreeToSix;
}

/// Builds the form string by string, keeping the pitch strictly ascending across the whole form.
class FormBuilder
{
public:
    FormBuilder(const Tuning &tuning, PitchClass parentMajor)
        : m_tuning(&tuning)
        , m_parentMajor(parentMajor)
    {
    }

    void appendString(int string, bool threeNoteGroup)
    {
        const std::span<const int> degrees =
            threeNoteGroup ? std::span<const int>(sevenOneTwo) : std::span<const int>(threeToSix);
        for (const int degree : degrees) {
            const StringFret position{string, nextFret(string, degreePitchClass(m_parentMajor, degree))};
            m_previousPitch = m_tuning->pitchAt(position);
            m_notes.push_back(ScaleNote{position, degree, groupOf(degree, threeNoteGroup)});
        }
    }

    std::vector<ScaleNote> take()
    {
        return std::move(m_notes);
    }

private:
    /// Lowest fret on `string` sounding `pitchClass` above the previous note (first note: lowest fret at all).
    [[nodiscard]] int nextFret(int string, PitchClass pitchClass) const
    {
        int fret = intervalUp(pitchClassOf(m_tuning->openPitch(string) + m_tuning->capo), pitchClass);
        while (m_tuning->pitchAt(StringFret{string, fret}) <= m_previousPitch) {
            fret += semitonesPerOctave;
        }
        return fret;
    }

    const Tuning *m_tuning; // not owned; a pointer rather than a reference so the builder stays assignable (CG C.12)
    PitchClass m_parentMajor;
    Midi m_previousPitch = -1;
    std::vector<ScaleNote> m_notes;
};

/// Which parent major degree a pitch class is, if any.
std::optional<int> parentDegreeOf(PitchClass parentMajor, PitchClass pitchClass)
{
    for (int degree = 1; degree <= degreesPerScale; ++degree) {
        if (degreePitchClass(parentMajor, degree) == pitchClass) {
            return degree;
        }
    }
    return std::nullopt;
}

/// The group a degree belongs to in the diagonal picture: 7-1-2 or 3-4-5-6, the root apart.
ScaleGroup groupOfDegree(int parentDegree)
{
    if (parentDegree == 1) {
        return ScaleGroup::Root;
    }
    return std::ranges::find(sevenOneTwo, parentDegree) != sevenOneTwo.end() ? ScaleGroup::SevenOneTwo
                                                                             : ScaleGroup::ThreeToSix;
}

/// The lowest fret of the parent major's root on the root string.
int rootFretOn(PitchClass parentMajor, RootString rootOn, const Tuning &tuning)
{
    const auto string = static_cast<int>(rootOn);
    return intervalUp(pitchClassOf(tuning.openPitch(string) + tuning.capo), parentMajor);
}

struct FretWindow {
    int low;
    int high;
};

/// Every scale note of `string` inside the window, low to high. A pitch the previous string already ended on (the
/// open position: G string fret 4 = open B) is kept once, on the open string.
void appendStringNotes(std::vector<ScaleNote> &notes,
                       PitchClass parentMajor,
                       const Tuning &tuning,
                       int string,
                       FretWindow window)
{
    for (int fret = window.low; fret <= window.high; ++fret) {
        const StringFret position{string, fret};
        const auto degree = parentDegreeOf(parentMajor, tuning.pitchClassAt(position));
        if (!degree) {
            continue;
        }
        if (!notes.empty() && tuning.pitchAt(notes.back().position) == tuning.pitchAt(position)) {
            notes.pop_back();
        }
        notes.push_back(ScaleNote{position, *degree, groupOfDegree(*degree)});
    }
}

} // namespace

PitchClass parentMajorOf(PitchClass tonic, int mode)
{
    assert(mode >= 1 && mode <= modeCount);
    return transpose(tonic, -majorScaleStep(mode));
}

int modeDegreeOf(int parentDegree, int mode)
{
    assert(mode >= 1 && mode <= modeCount);
    return ((parentDegree - mode + degreesPerScale) % degreesPerScale) + 1;
}

std::vector<ScaleNote> diagonalMajorForm(PitchClass parentMajor, RootString rootOn, const Tuning &tuning)
{
    assert(tuning.stringCount() == 6); // the diagonal form is defined for standard six strings (routine.md section 4)
    FormBuilder builder(tuning, parentMajor);
    // Root on 5A: string 6 starts with the 4-note group; root on 6E: string 6 starts with the 3-note group.
    bool threeNoteGroup = rootOn == RootString::Six;
    for (int string = 6; string >= 1; --string) {
        builder.appendString(string, threeNoteGroup);
        threeNoteGroup = !threeNoteGroup;
    }
    return builder.take();
}

std::vector<ScaleNote> verticalMajorForm(PitchClass parentMajor, RootString rootOn, const Tuning &tuning)
{
    assert(tuning.stringCount() == 6);
    constexpr int openPositionTop = 4; // open strings + four fingers (user 2026-12-07 "오픈")
    const int root = rootFretOn(parentMajor, rootOn, tuning);
    const FretWindow window = root == 0 ? FretWindow{0, openPositionTop} : FretWindow{root - 1, root + 2};
    std::vector<ScaleNote> notes;
    for (int string = 6; string >= 1; --string) {
        appendStringNotes(notes, parentMajor, tuning, string, window);
    }
    return notes;
}

std::vector<ScaleNote> horizontalMajorForm(PitchClass parentMajor, RootString rootOn, const Tuning &tuning)
{
    assert(tuning.stringCount() == 6);
    std::vector<ScaleNote> notes;
    appendStringNotes(notes, parentMajor, tuning, static_cast<int>(rootOn), FretWindow{0, horizontalFretLimit});
    return notes;
}

namespace
{

/// Semitone of each of a mode's seven degrees above its own tonic (the major scale rotated to start at the mode).
std::array<int, 7> modeSemitones(int mode)
{
    constexpr std::array<int, 7> major{0, 2, 4, 5, 7, 9, 11};
    const int base = major[static_cast<std::size_t>((mode - 1) % 7)];
    std::array<int, 7> rel{};
    for (std::size_t j = 0; j < rel.size(); ++j) {
        const int raw = major[(static_cast<std::size_t>(mode - 1) + j) % 7] - base;
        rel[j] = ((raw % 12) + 12) % 12;
    }
    return rel;
}

/// True when the mode degree at `deg` sits a semitone above one of the tonic 7th's tones (degrees 1, 3, 5, 7).
bool oneSemitoneAboveChordTone(const std::array<int, 7> &rel, std::size_t deg)
{
    return std::ranges::any_of(std::array<std::size_t, 4>{0, 2, 4, 6}, [&](std::size_t chord) {
        return rel[deg] == (rel[chord] + 1) % 12;
    });
}

} // namespace

std::array<bool, modeCount + 1> avoidDegrees(int mode)
{
    const std::array<int, 7> rel = modeSemitones(mode);
    std::array<bool, modeCount + 1> avoid{};
    avoid[2] = oneSemitoneAboveChordTone(rel, 1); // only the non-chord degrees 2, 4, 6 can be avoid notes
    avoid[4] = oneSemitoneAboveChordTone(rel, 3);
    avoid[6] = oneSemitoneAboveChordTone(rel, 5);
    return avoid;
}

int characteristicDegree(int mode)
{
    // The mode's altered/defining degree, but only when it is not itself an avoid note (user 2026-12-09): a note you
    // must handle carefully is not one to lean on for colour. So the dark modes whose defining note is the avoid note
    // — Ionian (4), Phrygian (b2), Aeolian (b6) — have none; Dorian (6), Lydian (#4), Mixolydian (b7), Locrian (b5)
    // keep theirs (each a chord tone or a clean colour note).
    constexpr std::array<int, modeCount + 1> defining{0, 4, 6, 2, 4, 7, 6, 5}; // [0] unused, Ionian..Locrian
    const int degree = (mode >= 1 && mode <= modeCount) ? defining[static_cast<std::size_t>(mode)] : 0;
    if (degree == 0) {
        return 0;
    }
    return avoidDegrees(mode)[static_cast<std::size_t>(degree)] ? 0 : degree;
}

} // namespace cc::theory
