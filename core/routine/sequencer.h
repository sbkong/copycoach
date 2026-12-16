// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/model/scorebuilder.h"
#include "core/model/timemap.h"

#include <cstdint>
#include <vector>

// Turns routine content (slot voicings, scale forms) into a playable Score and tick-stamped note events
// (routine-spec.md section 1 "슬롯 길이 · Arp / Chord", audio-engine.md section 8).
namespace cc::routine
{

enum class PlaybackStyle : std::uint8_t {
    Chord, // whole voicing on beat 1, held for the measure: one note value as long as the measure
    Arp, // one note per beat from the lowest string, rests fill the measure; too many notes -> eighths
};

using Voicing = std::vector<theory::StringFret>; // lowest string first is the usual order; sorted here anyway

/// One measure per slot (8 for the loops). Measures are packed per `style` and the time signature.
std::vector<model::MeasureSpec>
slotMeasures(const std::vector<Voicing> &slots, const model::TimeSignature &timeSig, PlaybackStyle style);

/// Scale run: every note one beat, ascending then descending (the top note is not repeated), last measure padded.
std::vector<model::MeasureSpec> scaleRunMeasures(const Voicing &ascendingForm, const model::TimeSignature &timeSig);

/// The note value of a picking pattern: an eighth, or a sixteenth when the measure is not a whole number of eighths.
model::Dur patternNoteDur(const model::TimeSignature &timeSig);

/// A looped picking pattern (rudiment.md section 5 rule 3): one note per `patternNoteDur` with its stroke, the pass
/// repeated until it ends on a bar line (4/4: six notes take three measures). `strokes` runs parallel to `pattern`.
std::vector<model::MeasureSpec> patternMeasures(const Voicing &pattern,
                                                const std::vector<theory::PickStroke> &strokes,
                                                const model::TimeSignature &timeSig);

struct NoteEvent {
    model::Tick onTick = 0; // absolute
    model::Tick offTick = 0; // absolute
    int string = 0;
    int fret = 0;
    theory::Midi pitch = 0;
    std::size_t measureIndex = 0;
    std::size_t track = 0; // the score track the beat came from (the drone is a second track)
};

/// All sounding notes of a score in tick order (rests and ties-to-next produce no separate events). A measure with
/// a swing ratio plays its off-beat eighths late (Score::swingAt; until 2026-12-16 the ratio was kept in the score
/// and never played).
std::vector<NoteEvent> noteEvents(const model::Score &score);

/// The score's swing as the sound has it, both ways. soundingTick: when the note written at a tick is heard (only
/// the off-beat eighth of a beat moves). writtenTick: where in the notation the moment heard at a tick stands,
/// the beat stretched evenly either side of that eighth, so a line drawn there reaches a swung note as it sounds.
/// Outside the score, or in a bar that is not swung: the tick itself.
model::Tick soundingTick(const model::Score &score, model::Tick writtenTick);
model::Tick writtenTick(const model::Score &score, model::Tick soundingTick);

} // namespace cc::routine
