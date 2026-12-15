// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// RoutineSession: slotList for the three implemented modules, selection, mix masks, score building.
#include "ui/routine/routinehelp.h"
#include "ui/routine/routinesession.h"

#include <catch2/catch_test_macros.hpp>

#include <QSignalSpy>
#include <QStringList>

#include <algorithm>
#include <array>

using namespace cc;
using namespace cc::ui;

namespace
{

RoutineSession makeSession()
{
    routine::RoutineState state;
    state.moduleId = "02";
    state.modeId = "diatonic-loop";
    return {routine::builtInRoutineDefinition(), state};
}

} // namespace

TEST_CASE("routine session: module 02 in C gives the eight shell slotList with roman numerals and colours")
{
    RoutineSession session = makeSession();
    REQUIRE(session.slotList().size() == 8);
    REQUIRE(session.slotList()[0].name == QStringLiteral("Cmaj7"));
    REQUIRE(session.slotList()[0].roman == QStringLiteral("Imaj7"));
    REQUIRE(session.slotList()[0].rootString == QStringLiteral("6번줄"));
    REQUIRE(session.slotList()[0].chordColor == theme::Token::ChordTonicColor);
    REQUIRE(session.slotList()[1].name == QStringLiteral("Fmaj7"));
    REQUIRE(session.slotList()[6].name == QStringLiteral("G7"));
    REQUIRE(session.slotList()[6].chordColor == theme::Token::ChordNontonicColor);
    // the colour is the function (user 2026-12-15): no 4th degree of the key in the chord = tonic (I iii vi),
    // else non-tonic. Circle of fifths in C: Cmaj7 Fmaj7 Bm7b5 Em7 Am7 Dm7 G7 Cmaj7.
    const std::array<bool, 8> tonic{true, false, false, true, true, false, false, true};
    for (std::size_t i = 0; i < tonic.size(); ++i) {
        const theme::Token expected = tonic[i] ? theme::Token::ChordTonicColor : theme::Token::ChordNontonicColor;
        REQUIRE(session.slotList()[i].chordColor == expected);
    }
    REQUIRE(session.slotList()[0].notes.size() == 3); // upper off by default
    REQUIRE(session.slotList()[0].notes[0].isRoot);
    REQUIRE(session.slotList()[0].notes[0].degreeLabel == QStringLiteral("R"));
    REQUIRE(session.state().options.at("order") == "circle5");

    session.setOption("upper", "on");
    REQUIRE(session.slotList()[0].notes.size() == 5);
    REQUIRE(session.slotList()[0].notes[3].kind == DotKind::Upper);
    REQUIRE(session.slotList()[0].notes[3].degreeLabel == QStringLiteral("5"));
    REQUIRE(session.slotList()[0].notes[4].degreeLabel == QStringLiteral("9"));
}

TEST_CASE("routine help: every built-in module, mode and option has a line")
{
    for (const routine::ModuleDefinition &module : routine::builtInRoutineDefinition().modules) {
        INFO(module.id);
        REQUIRE_FALSE(moduleHelp(module.id).isEmpty());
        for (const routine::ModeDefinition &mode : module.modes) {
            INFO(mode.id);
            REQUIRE_FALSE(modeHelp(mode.id).isEmpty());
            for (const auto &[name, values] : mode.options) {
                INFO(name);
                REQUIRE_FALSE(optionHelp(name).isEmpty());
            }
        }
    }
    REQUIRE_FALSE(optionHelp("drop2").isEmpty()); // the inspector's switch, not a mode option
    REQUIRE(optionHelp("no-such-option").isEmpty());
}

TEST_CASE("routine session: a loaded state gets the mode's default options and drops another mode's value")
{
    // User 2026-11-27: at start the inspector showed no option selected, and an "upper" value saved by the
    // secondary-dominant mode made the diatonic loop draw no upper layer while looking switched on.
    routine::RoutineState state;
    state.moduleId = "02";
    state.modeId = "diatonic-loop";
    state.options["upper"] = "diatonic";
    const RoutineSession session(routine::builtInRoutineDefinition(), state);
    REQUIRE(session.state().options.at("order") == "circle5");
    REQUIRE(session.state().options.at("upper") == "off");
}

TEST_CASE("routine session: secondary dominant mode names the turned slots V7/x and layers tensions")
{
    RoutineSession session = makeSession();
    session.setMode("secondary-dominant");
    REQUIRE(session.state().options.at("upper") == "off");
    const std::vector<Slot> &chords = session.slotList();
    REQUIRE(chords.size() == 8);
    REQUIRE(chords[0].name == QStringLiteral("C7"));
    REQUIRE(chords[0].roman == QStringLiteral("V7/IV"));
    REQUIRE(chords[1].roman == QStringLiteral("IVmaj7"));
    REQUIRE(chords[2].roman == QStringLiteral("V7/iii"));
    REQUIRE(chords[4].name == QStringLiteral("A7"));
    REQUIRE(chords[4].roman == QStringLiteral("V7/ii"));
    REQUIRE(chords[5].roman == QStringLiteral("V7/V"));
    REQUIRE(chords[6].roman == QStringLiteral("V7"));
    // a turned slot takes the secondary dominant's colour; the diatonic ones keep their function's
    const std::array<theme::Token, 8> colours{theme::Token::ChordSecondaryColor, // C7  V7/IV
                                              theme::Token::ChordNontonicColor, // Fmaj7
                                              theme::Token::ChordSecondaryColor, // B7  V7/iii
                                              theme::Token::ChordSecondaryColor, // E7  V7/vi
                                              theme::Token::ChordSecondaryColor, // A7  V7/ii
                                              theme::Token::ChordSecondaryColor, // D7  V7/V
                                              theme::Token::ChordNontonicColor, // G7  V7
                                              theme::Token::ChordTonicColor}; // Cmaj7
    for (std::size_t i = 0; i < colours.size(); ++i) {
        REQUIRE(chords[i].chordColor == colours[i]);
    }
    REQUIRE(chords[0].notes.size() == 3);

    session.setOption("upper", "chromatic");
    REQUIRE(session.slotList()[4].notes.size() == 5);
    REQUIRE(session.slotList()[4].notes[3].degreeLabel == QStringLiteral("b13"));
    REQUIRE(session.slotList()[4].notes[4].degreeLabel == QStringLiteral("b9"));
    REQUIRE(session.slotList()[4].notes[4].noteName == QStringLiteral("B♭")); // ♭ on screen (2026-12-07)
    session.setOption("upper", "diatonic");
    REQUIRE(session.slotList()[4].notes[4].degreeLabel == QStringLiteral("9"));
    REQUIRE(session.slotList()[4].notes[4].noteName == QStringLiteral("B"));
    REQUIRE(session.slotList()[0].notes[3].degreeLabel == QStringLiteral("13"));
}

TEST_CASE("routine session: secondary dominant marks the one shell note it changed as altered (spec 2.5)")
{
    RoutineSession session = makeSession();
    for (const Slot &slot : session.slotList()) {
        for (const SlotNote &note : slot.notes) {
            REQUIRE(!note.altered); // the diatonic loop has nothing outside the key
        }
    }
    session.setMode("secondary-dominant");
    session.setOption("upper", "chromatic");
    const auto alteredNames = [](const Slot &slot) {
        QStringList names;
        for (const SlotNote &note : slot.notes) {
            if (note.altered) {
                names.append(note.noteName);
            }
        }
        return names;
    };
    const std::vector<Slot> &chords = session.slotList();
    REQUIRE(alteredNames(chords[0]) == QStringList{QStringLiteral("B♭")}); // C7: the 7
    REQUIRE(alteredNames(chords[1]).isEmpty()); // Fmaj7 kept
    REQUIRE(alteredNames(chords[2]) == QStringList{QStringLiteral("E♭")}); // B7: the 3 (flat spelling)
    REQUIRE(alteredNames(chords[4]) == QStringList{QStringLiteral("D♭")}); // A7: the 3, not the b9 tension
    REQUIRE(alteredNames(chords[6]).isEmpty()); // G7 kept
    REQUIRE(alteredNames(chords[7]).isEmpty());
}

TEST_CASE("routine session: the upper four of module 02 is named as in the original section 4 table (spec 2.7)")
{
    RoutineSession session = makeSession();
    REQUIRE(session.slotList()[0].upperFour.isEmpty()); // upper off: nothing above the shell
    session.setOption("upper", "on");
    const std::vector<Slot> &chords = session.slotList();
    REQUIRE(chords[0].upperFour == QStringLiteral("Em7")); // Cmaj9
    REQUIRE(chords[1].upperFour == QStringLiteral("Am7")); // Fmaj9
    REQUIRE(chords[2].upperFour == QStringLiteral("Dm")); // Bm7b5: triad only
    REQUIRE(chords[3].upperFour == QStringLiteral("G")); // Em7: triad only
    REQUIRE(chords[4].upperFour == QStringLiteral("Cmaj7")); // Am9
    REQUIRE(chords[5].upperFour == QStringLiteral("Fmaj7")); // Dm9
    const QStringList g13 = chords[6].upperFour.split(QStringLiteral("\u00b7"));
    REQUIRE(g13.size() == 4); // G13 spells no chord: the four note names instead
    REQUIRE(g13.contains(QStringLiteral("E")));
    REQUIRE(g13.contains(QStringLiteral("A")));

    session.setMode("secondary-dominant");
    session.setOption("upper", "chromatic");
    REQUIRE(session.slotList()[2].upperFour == QStringLiteral("Am7\u266d5")); // B7(b9 b13) above B, ♭ on screen
    REQUIRE(session.slotList()[4].upperFour == QStringLiteral("Gm7\u266d5")); // A7(b9 b13) above A
}

TEST_CASE("routine session: the root display option is applied to playback (spec section 1)")
{
    RoutineSession session = makeSession();
    REQUIRE(session.buildScore().measures[0].beats[0].notes.size() == 3);
    const QSignalSpy changed(&session, &RoutineSession::slotsChanged);
    session.setRootDisplay(RootDisplay::Hide);
    REQUIRE(changed.count() == 1);
    REQUIRE(session.slotList()[0].notes.size() == 3); // the dots themselves are untouched
    const auto hidden = session.buildScore().measures[0].beats[0].notes;
    REQUIRE(hidden.size() == 2);
    for (const model::Note &note : hidden) {
        REQUIRE(note.string != 6); // the root sat on string 6
    }
    session.setRootDisplay(RootDisplay::Only);
    const auto only = session.buildScore().measures[0].beats[0].notes;
    REQUIRE(only.size() == 1);
    REQUIRE(only[0].string == 6);
    REQUIRE(rootDisplayOf(QStringLiteral("hide")) == RootDisplay::Hide);
    REQUIRE(rootDisplayOf(QStringLiteral("anything")) == RootDisplay::Show);
}

TEST_CASE("routine session: modules 01 and 03 build their slotList; options reset on mode change")
{
    RoutineSession session = makeSession();
    session.setModule("01");
    REQUIRE(session.state().modeId == "diagonal");
    REQUIRE(session.slotList().size() == 1);
    REQUIRE(session.slotList()[0].isScaleRun);
    REQUIRE(session.slotList()[0].notes.size() == 21);
    REQUIRE(session.slotList()[0].name == QStringLiteral("C 이오니안"));
    session.setOption("mode", "7");
    REQUIRE(session.slotList()[0].name == QStringLiteral("C 로크리안"));
    const auto &notes = session.slotList()[0].notes;
    const auto root = std::ranges::find_if(notes, [](const SlotNote &n) {
        return n.isRoot;
    });
    REQUIRE(root != notes.end());
    REQUIRE(root->degreeLabel == QStringLiteral("1"));
    REQUIRE(root->noteName == QStringLiteral("C")); // labels follow the practised note, not the parent major

    session.setModule("03");
    REQUIRE(session.state().modeId == "closed");
    REQUIRE(session.slotList().size() == 8);
    REQUIRE(session.slotList()[0].name == QStringLiteral("C"));
    REQUIRE(session.slotList()[0].notes.size() == 3);
    session.setMode("open");
    REQUIRE(session.state().options.at("cycle") == "2-7");
    REQUIRE(session.slotList().size() == 8);
}

TEST_CASE("routine session: a mode's options come back when the user returns to it")
{
    // User 2026-11-28: drop 2 (upper on) was off again after a visit to another module.
    RoutineSession session = makeSession();
    session.setModule("02");
    session.setOption("upper", "on");
    session.setModule("01");
    REQUIRE_FALSE(session.state().options.contains("upper"));
    session.setModule("02");
    REQUIRE(session.state().options.at("upper") == "on");
    session.setMode("secondary-dominant");
    REQUIRE(session.state().options.at("upper") == "off"); // its own default, never visited
    session.setMode("diatonic-loop");
    REQUIRE(session.state().options.at("upper") == "on");
    REQUIRE(session.state().modeOptions.at("diatonic-loop").at("upper") == "on"); // what gets saved
}

TEST_CASE("routine session: a scale run spans several measures that all show and seek as its one slot")
{
    RoutineSession session = makeSession();
    session.setModule("01");
    const model::Score score = session.buildScore();
    const auto last = static_cast<int>(score.measures.size()) - 1;
    REQUIRE(last > 0);
    REQUIRE(session.measureOfSlot(0) == 0);
    REQUIRE(session.slotOfMeasure(last) == 0);
    REQUIRE(session.slotOfMeasure(last + 1) == -1);
    session.setPlayingMeasure(last); // the engine reports measures; the dots stayed on slot 0 only for measure 0
    REQUIRE(session.playingSlot() == 0);
    session.setPlayingMeasure(-1);
    REQUIRE(session.playingSlot() == -1);
    session.setModule("02"); // one measure per slot again
    REQUIRE(session.measureOfSlot(3) == 3);
    REQUIRE(session.slotOfMeasure(7) == 7);
}

TEST_CASE("routine session: the scale drone adds a second staff and the fretboard keeps one slot")
{
    // User 2026-12-08: the scale plays over a root+fifth drone, shown as a duet on its own staff (user 2026-12-09:
    // a second staff, not a second voice, so the drone never collides with the melody). On by default.
    RoutineSession session = makeSession();
    session.setModule("01");
    REQUIRE(session.scaleDrone()); // default on
    const model::Score withDrone = session.buildScore();
    REQUIRE(withDrone.tracks.size() == 2); // the melody staff and the drone staff
    const auto droneBeats = std::ranges::any_of(withDrone.measures, [](const model::Measure &measure) {
        return std::ranges::any_of(measure.beats, [](const model::Beat &beat) {
            return beat.track == 1;
        });
    });
    REQUIRE(droneBeats); // the drone is on the second track
    REQUIRE(session.slotList().size() == 1); // but the fretboard still shows the one scale slot, no drone dots
    session.setScaleDrone(false);
    REQUIRE(session.buildScore().tracks.size() == 1); // off: one staff
}

TEST_CASE("routine session: selection and the playable score")
{
    RoutineSession session = makeSession();
    const QSignalSpy selected(&session, &RoutineSession::selectionChanged);
    session.setSelectedSlot(3);
    session.setSelectedSlot(3);
    session.setSelectedSlot(8); // out of range: ignored
    REQUIRE(session.selectedSlot() == 3);
    REQUIRE(selected.count() == 1);

    session.setTempo(300.0);
    REQUIRE(session.state().tempoBpm == theory::tempoMaxBpm);
    const model::Score score = session.buildScore();
    REQUIRE(score.measures.size() == 8);
    REQUIRE(score.initialTempoBpm == theory::tempoMaxBpm);
    session.setPlaybackStyle(routine::PlaybackStyle::Arp);
    REQUIRE(session.buildScore().measures[0].beats.size() == 4); // 3 notes + rest
}

TEST_CASE("routine session: the rudiment module is a looped two-string picking pattern with strokes")
{
    // docs/features/rudiment.md sections 5, 10 and 15.
    RoutineSession session = makeSession();
    session.setScaleDrone(true);
    session.setModule("05");
    REQUIRE(session.state().modeId == "two-string");
    REQUIRE(session.slotList().size() == 1);
    const Slot &one = session.slotList().front();
    REQUIRE(one.isScaleRun);
    REQUIRE(one.name == QStringLiteral("C 메이저"));
    REQUIRE(one.notes.size() == 2); // strings 5 and 4, one note each: B2 | E2
    REQUIRE(one.pattern == std::vector<theory::StringFret>{{5, 2}, {4, 2}});
    REQUIRE(one.pickStrokes == std::vector<theory::PickStroke>{theory::PickStroke::Down, theory::PickStroke::Up});
    REQUIRE(one.crossing == theory::StringCrossing::Outside);

    session.setOption("notes", "3"); // the higher string follows: "same"
    session.setOption("start", "up");
    session.setRootDisplay(RootDisplay::Hide); // must not thin a picking pattern
    REQUIRE(session.slotList().front().notes.size() == 6);
    REQUIRE(session.slotList().front().crossing == theory::StringCrossing::Inside);
    const model::Score score = session.buildScore();
    REQUIRE(score.tracks.size() == 1); // no drone under a rudiment, whatever the scale's setting
    REQUIRE(score.measures.size() == 3); // six eighths against eight a bar: three bars until it loops
    std::size_t index = 0;
    for (const model::Measure &measure : score.measures) {
        REQUIRE(measure.beats.size() == 8);
        for (const model::Beat &beat : measure.beats) {
            REQUIRE(beat.dur == model::Dur::Eighth);
            REQUIRE(beat.pick == (index % 2 == 0 ? theory::PickStroke::Up : theory::PickStroke::Down));
            ++index;
        }
    }
    // the lit note follows the eighths and wraps with the pass: the 8th eighth is the pass's 2nd note again
    const model::Tick eighth = model::durationTicks(model::Dur::Eighth);
    session.setPlayingTick(7 * eighth);
    REQUIRE(session.playingScalePosition() == session.slotList().front().pattern[1]);
    session.setPlayingTick(23 * eighth);
    REQUIRE(session.playingScalePosition() == session.slotList().front().pattern[5]);
}

TEST_CASE("routine session: the rudiment's uneven counts, ways, roll and pedal reach the slot")
{
    // docs/features/rudiment.md section 15 (user 2026-12-10 "종류가 빈약한 것 같아 ... 다 넣어").
    RoutineSession session = makeSession();
    session.setModule("05");
    session.setOption("notes", "3");
    session.setOption("notes_high", "1");
    REQUIRE(session.slotList().front().pattern == std::vector<theory::StringFret>{{5, 2}, {5, 3}, {5, 5}, {4, 2}});
    session.setOption("pair", "64"); // one string skipped
    REQUIRE(session.slotList().front().pattern.back().string == 4);
    REQUIRE(session.slotList().front().pattern.front().string == 6);
    session.setOption("pair", "54");
    session.setOption("notes", "2");
    session.setOption("notes_high", "same");
    session.setOption("way", "both");
    const Slot both = session.slotList().front();
    REQUIRE(both.pattern.size() == 6); // B2 C3 E2 F3, then E2 C3 on the way back
    REQUIRE(both.notes.size() == 4); // four dots: a position that comes twice is drawn once
    REQUIRE(both.pickStrokes.size() == both.pattern.size());

    session.setMode("three-string");
    const Slot roll = session.slotList().front();
    REQUIRE(roll.isScaleRun);
    REQUIRE(roll.pattern.size() == 6); // three strings, the roll twice so the strokes come round
    REQUIRE(roll.notes.size() == 3);
    REQUIRE(roll.pattern[0].string == 4); // strings 4, 3, 2 by default
    REQUIRE(roll.pattern[1].string == 3);
    session.setOption("roll", "backward");
    REQUIRE(session.slotList().front().pattern[1].string == 2); // low, high, middle
    REQUIRE(session.buildScore().measures.size() == 3);

    session.setMode("pedal-tone");
    const Slot pedal = session.slotList().front();
    REQUIRE(pedal.pattern == std::vector<theory::StringFret>{{5, 2}, {4, 2}, {5, 2}, {4, 3}});
    REQUIRE(pedal.notes.size() == 3); // the pedal note is one dot
    REQUIRE(pedal.crossing == theory::StringCrossing::Outside);
    REQUIRE(session.buildScore().measures.size() == 1); // four eighths, twice a bar
    session.setOption("hold", "high");
    REQUIRE(session.slotList().front().pattern.front() == theory::StringFret{4, 2});
}
