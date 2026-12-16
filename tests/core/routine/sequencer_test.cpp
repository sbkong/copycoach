// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// routine-spec.md section 1 (slot length, Arp / Chord) and section 2.10 criterion 4.
#include "core/audio/command.h"
#include "core/audio/sequence.h"
#include "core/routine/sequencer.h"
#include "core/theory/scaleform.h"
#include "core/theory/shellvoicing.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace cc;
using namespace cc::routine;

namespace
{

model::Score scoreOf(const std::vector<model::MeasureSpec> &measures, model::TimeSignature timeSig)
{
    model::IdGenerator ids = model::IdGenerator::seeded(3);
    model::ScoreSpec spec;
    spec.timeSig = timeSig;
    spec.measures = measures;
    return model::buildScore(spec, ids);
}

std::vector<Voicing> shellSlotVoicings(theory::PitchClass key)
{
    const theory::Tuning tuning = theory::Tuning::standardSix();
    std::vector<Voicing> slots;
    for (const theory::ShellSlot &slot : theory::shellLoop(key, theory::LoopOrder::Circle5, tuning)) {
        slots.push_back(theory::shellNotes(slot, tuning));
    }
    return slots;
}

} // namespace

TEST_CASE("sequencer: Chord style sounds the voicing once per slot for the whole measure")
{
    const auto measures = slotMeasures(shellSlotVoicings(0), model::TimeSignature{4, 4}, PlaybackStyle::Chord);
    REQUIRE(measures.size() == 8);
    const auto events = noteEvents(scoreOf(measures, model::TimeSignature{4, 4}));
    REQUIRE(events.size() == 24U);
    REQUIRE(events[0].onTick == 0);
    REQUIRE(events[0].offTick == 3840);
    REQUIRE(events[3].onTick == 3840); // slot 2 starts at measure 2
    REQUIRE(events[0].pitch == 48); // C3 on string 6 fret 8
    // one strum = one note value as long as the measure (user 2026-12-02), not four tied quarters
    REQUIRE(measures[0].beats.size() == 1);
    REQUIRE(measures[0].beats[0].dur == model::Dur::Whole);
    REQUIRE(measures[0].beats[0].dots == 0);
    REQUIRE_FALSE(measures[0].beats[0].tieToNext);
}

TEST_CASE("sequencer: Chord style writes a dotted half in 3/4 and ties whole + quarter in 5/4")
{
    const Voicing shell{{6, 8}, {4, 9}, {3, 9}};
    const auto threeFour = slotMeasures({shell}, model::TimeSignature{3, 4}, PlaybackStyle::Chord);
    REQUIRE(threeFour[0].beats.size() == 1);
    REQUIRE(threeFour[0].beats[0].dur == model::Dur::Half);
    REQUIRE(threeFour[0].beats[0].dots == 1);
    const auto fiveFour = slotMeasures({shell}, model::TimeSignature{5, 4}, PlaybackStyle::Chord);
    REQUIRE(fiveFour[0].beats.size() == 2);
    REQUIRE(fiveFour[0].beats[0].dur == model::Dur::Whole);
    REQUIRE(fiveFour[0].beats[0].tieToNext);
    REQUIRE(fiveFour[0].beats[1].dur == model::Dur::Quarter);
    REQUIRE_FALSE(fiveFour[0].beats[1].tieToNext);
    const auto events = noteEvents(scoreOf(fiveFour, model::TimeSignature{5, 4}));
    REQUIRE(events.size() == 3U); // still one sounding per string
    REQUIRE(events[0].offTick == 4800);
}

TEST_CASE("sequencer: Arp style plays one note per beat from the lowest string and rests the remainder")
{
    const auto measures = slotMeasures(shellSlotVoicings(0), model::TimeSignature{4, 4}, PlaybackStyle::Arp);
    const auto events = noteEvents(scoreOf(measures, model::TimeSignature{4, 4}));
    REQUIRE(events.size() == 24U);
    REQUIRE(events[0].onTick == 0);
    REQUIRE(events[1].onTick == 960);
    REQUIRE(events[2].onTick == 1920);
    REQUIRE(events[2].offTick == 2880); // beat 4 is a rest
    REQUIRE(events[3].onTick == 3840);
    REQUIRE(events[0].pitch < events[1].pitch);
    REQUIRE(events[1].pitch < events[2].pitch);
    REQUIRE(measures[0].beats.size() == 4);
    REQUIRE(measures[0].beats[3].notes.empty());
}

TEST_CASE("sequencer: three notes in 3/4 leave no rest; five notes in 4/4 become eighths (section 1)")
{
    const Voicing shell{{6, 8}, {4, 9}, {3, 9}};
    const auto threeFour = slotMeasures({shell}, model::TimeSignature{3, 4}, PlaybackStyle::Arp);
    REQUIRE(threeFour[0].beats.size() == 3);
    REQUIRE(threeFour[0].beats[2].notes.size() == 1);

    const Voicing five{{6, 8}, {4, 9}, {3, 9}, {2, 8}, {1, 10}};
    const auto fourFour = slotMeasures({five}, model::TimeSignature{4, 4}, PlaybackStyle::Arp);
    REQUIRE(fourFour[0].beats.size() == 8);
    REQUIRE(fourFour[0].beats[0].dur == model::Dur::Eighth);
    REQUIRE(fourFour[0].beats[4].notes.size() == 1);
    REQUIRE(fourFour[0].beats[5].notes.empty());
}

TEST_CASE("sequencer: scale run climbs the form then descends, one note per beat, last measure padded")
{
    const theory::Tuning tuning = theory::Tuning::standardSix();
    Voicing form;
    for (const theory::ScaleNote &n : theory::diagonalMajorForm(0, theory::RootString::Five, tuning)) {
        form.push_back(n.position);
    }
    const auto measures = scaleRunMeasures(form, model::TimeSignature{4, 4});
    REQUIRE(measures.size() == 11); // 21 up + 20 down = 41 beats -> 10 full measures + 1
    const auto events = noteEvents(scoreOf(measures, model::TimeSignature{4, 4}));
    REQUIRE(events.size() == 41);
    for (std::size_t i = 1; i < 21; ++i) {
        REQUIRE(events[i].pitch > events[i - 1].pitch);
    }
    for (std::size_t i = 21; i < 41; ++i) {
        REQUIRE(events[i].pitch < events[i - 1].pitch);
    }
    REQUIRE(events.back().pitch == events.front().pitch);
    REQUIRE(measures.back().beats[3].notes.empty());
}

TEST_CASE("sequencer: a picking pattern is eighths with strokes, repeated until it ends on a bar line")
{
    // rudiment.md section 5 rule 3: 4/4 holds eight eighths; passes of 2, 4 and 8 notes fill one measure, 6 take three.
    const model::TimeSignature fourFour{4, 4};
    const auto measuresFor = [&](std::size_t notes) {
        Voicing pattern;
        std::vector<theory::PickStroke> strokes;
        for (std::size_t i = 0; i < notes; ++i) {
            pattern.push_back({i < notes / 2 ? 5 : 4, static_cast<int>(2 + i)});
            strokes.push_back(i % 2 == 0 ? theory::PickStroke::Down : theory::PickStroke::Up);
        }
        return patternMeasures(pattern, strokes, fourFour);
    };
    CHECK(measuresFor(2).size() == 1);
    CHECK(measuresFor(4).size() == 1);
    CHECK(measuresFor(8).size() == 1);
    const auto six = measuresFor(6);
    REQUIRE(six.size() == 3);
    for (const model::MeasureSpec &measure : six) {
        REQUIRE(measure.beats.size() == 8);
        for (const model::BeatSpec &beat : measure.beats) {
            REQUIRE(beat.dur == model::Dur::Eighth);
            REQUIRE(beat.notes.size() == 1);
        }
    }
    // the strokes keep alternating across the bar lines and the loop point: note 24 would be a downstroke again
    CHECK(six[0].beats[0].pick == theory::PickStroke::Down);
    CHECK(six[0].beats[7].pick == theory::PickStroke::Up);
    CHECK(six[1].beats[0].pick == theory::PickStroke::Down);
    CHECK(six[2].beats[7].pick == theory::PickStroke::Up);
    CHECK(six[0].beats[6].notes.front() == six[0].beats[0].notes.front()); // the pass starts over at its 7th note
    CHECK(patternNoteDur({6, 8}) == model::Dur::Eighth);
    CHECK(patternNoteDur({7, 16}) == model::Dur::Sixteenth);
    CHECK(patternMeasures({}, {}, fourFour).empty());
}

TEST_CASE("sequencer: swing plays the off-beat eighth late and leaves triplets, sixteenths and 6/8 alone")
{
    // 2026-12-16: the swing ratio was kept in the score and never reached the sound.
    using model::Dur;
    const theory::StringFret a{3, 2};
    const model::MeasureSpec eighths{{{Dur::Eighth, {a}}, {Dur::Eighth, {a}}, {Dur::Quarter, {a}}, {Dur::Half, {a}}}};
    model::Score score = scoreOf({eighths, eighths}, {4, 4});
    const auto onTicks = [](const model::Score &played) {
        std::vector<model::Tick> ticks;
        for (const NoteEvent &event : noteEvents(played)) {
            ticks.push_back(event.onTick);
        }
        return ticks;
    };
    REQUIRE(onTicks(score) == std::vector<model::Tick>{0, 480, 960, 1920, 3840, 4320, 4800, 5760});
    score.initialSwingRatio = 2.0 / 3.0;
    score.measures[1].swingRatio = model::straightSwing; // bar 2 goes back to straight
    REQUIRE(onTicks(score) == std::vector<model::Tick>{0, 640, 960, 1920, 3840, 4320, 4800, 5760});
    const std::vector<NoteEvent> swung = noteEvents(score);
    REQUIRE(swung[0].offTick == 640); // the first of the pair is long ...
    REQUIRE(swung[1].offTick == 960); // ... the second short, and the beat after it on time

    // the two ways between the notation and the sound: a click on the written off-beat goes where it is heard,
    // and a line drawn at the written place of the moment heard reaches that note as it sounds
    REQUIRE(soundingTick(score, 480) == 640);
    REQUIRE(soundingTick(score, 240) == 240);
    REQUIRE(writtenTick(score, 640) == 480);
    REQUIRE(writtenTick(score, 320) == 240); // half way through the long first eighth
    REQUIRE(writtenTick(score, 800) == 720);
    REQUIRE(writtenTick(score, 960) == 960);
    REQUIRE(writtenTick(score, 3840 + 480) == 3840 + 480); // bar 2 is straight
    REQUIRE(soundingTick(score, 3840 + 480) == 3840 + 480);
    REQUIRE(writtenTick(score, 99999) == 99999); // outside the score

    // an off-beat staccato eighth is half of what is left of the beat
    model::Score staccato = scoreOf({eighths}, {4, 4});
    staccato.initialSwingRatio = 2.0 / 3.0;
    staccato.measures[0].beats[1].staccato = true;
    REQUIRE(noteEvents(staccato)[1].offTick == 800);

    // sixteenths stay where they are written; only the eighth in the middle of the beat moves
    const model::MeasureSpec sixteenths{{{Dur::Sixteenth, {a}},
                                         {Dur::Sixteenth, {a}},
                                         {Dur::Sixteenth, {a}},
                                         {Dur::Sixteenth, {a}},
                                         {Dur::Quarter, {a}},
                                         {Dur::Half, {a}}}};
    model::Score fine = scoreOf({sixteenths}, {4, 4});
    fine.initialSwingRatio = 2.0 / 3.0;
    REQUIRE(onTicks(fine) == std::vector<model::Tick>{0, 240, 640, 720, 960, 1920});

    // a triplet is its own division of the beat
    const model::MeasureSpec three{{{Dur::Eighth, {a}}, {Dur::Eighth, {a}}, {Dur::Eighth, {a}}}};
    model::Score triplet = scoreOf({three}, {3, 8}); // room for the written values; the ratio makes it a beat
    triplet.initialTimeSig = {1, 4};
    model::Tick tick = 0;
    for (model::Beat &beat : triplet.measures[0].beats) {
        beat.tuplet = model::Tuplet{3, 2};
        beat.tick = tick;
        tick += beat.ticks();
    }
    triplet.initialSwingRatio = 2.0 / 3.0;
    REQUIRE(onTicks(triplet) == std::vector<model::Tick>{0, 320, 640});

    // 6/8: the eighth is the beat, there is no pair to swing
    const model::MeasureSpec six{
        {{Dur::Eighth, {a}}, {Dur::Eighth, {a}}, {Dur::Eighth, {a}}, {Dur::Quarter, {a}, false}, {Dur::Eighth, {a}}}};
    model::Score compound = scoreOf({six}, {6, 8});
    compound.initialSwingRatio = 2.0 / 3.0;
    REQUIRE(onTicks(compound) == std::vector<model::Tick>{0, 480, 960, 1440, 2400});
}

TEST_CASE("sequence: a second-track note plays on the sustained drone channel, the melody on its own")
{
    // User 2026-12-09: the drone must ring (a sustained pad channel), not decay like the melody's guitar.
    std::vector<cc::routine::NoteEvent> events;
    events.push_back(cc::routine::NoteEvent{0, 100, 6, 0, 40, 0, 0}); // track 0: the melody
    events.push_back(cc::routine::NoteEvent{0, 100, 5, 0, 45, 0, 1}); // track 1: the drone
    const cc::model::Score score;
    const cc::audio::NoteSequence seq = cc::audio::makeNoteSequence(events, score);
    REQUIRE(seq.notes.size() == 2);
    REQUIRE(std::ranges::any_of(seq.notes, [](const cc::audio::SequencedNote &n) {
        return n.channel == cc::audio::droneChannel;
    }));
    REQUIRE(std::ranges::any_of(seq.notes, [](const cc::audio::SequencedNote &n) {
        return n.channel == -1; // the melody uses the player's instrument channel
    }));
}
