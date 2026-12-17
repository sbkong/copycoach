// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The lick module (docs/features/lick.md): the library over the lick folder, the session playing the current lick
// in the key being practised, and the inspector's lick group. The file is the hand-written Guitar Pro fixture:
// "Lick 1" (two bars, G major, G7) and "CopyCoach fixture 2" (one bar).
#include "core/model/scorebuilder.h"
#include "core/routine/definition.h"
#include "core/routine/rhythm.h"
#include "core/routine/sequencer.h"
#include "core/routine/state.h"
#include "generated/settingkeys.h"
#include "ui/routine/instrumentpanel.h"
#include "ui/routine/licklibrary.h"
#include "ui/routine/lickpanel.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

using namespace cc;
using namespace cc::ui;

namespace
{

constexpr theory::PitchClass pitchG = 7;
constexpr theory::PitchClass pitchA = 9;

std::filesystem::path gpFixture()
{
    return std::filesystem::path(CC_FIXTURE_DIR) / "score" / "gp-fixture.gp";
}

std::filesystem::path emptyFolder(const char *name)
{
    const auto folder = std::filesystem::temp_directory_path() / "copycoach-tests" / name;
    std::filesystem::remove_all(folder);
    return folder;
}

routine::RoutineState lickState(const std::string &lickId = {})
{
    routine::RoutineState state;
    state.moduleId = "06";
    state.modeId = "lick";
    state.currentKey = pitchG;
    state.lickId = lickId;
    return state;
}

struct Fixture {
    std::filesystem::path folder;
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), lickState()};
    LickLibrary library;
    QAction import{nullptr};
    QAction remove{nullptr};

    explicit Fixture(const char *name)
        : folder(emptyFolder(name))
        , library(folder, session)
    {
        REQUIRE(theme.load(std::filesystem::path(CC_DATA_DIR) / "ui" / "theme-dark.json"));
    }
};

} // namespace

TEST_CASE("lick library: no lick gives an empty board; a registered file is played from its copy")
{
    Fixture f("lick-library");
    REQUIRE(f.library.licks().empty());
    REQUIRE(f.library.current() == nullptr);
    REQUIRE(f.session.slotList().empty());
    REQUIRE(f.session.buildScore().measures.empty());

    QSignalSpy changed(&f.library, &LickLibrary::changed);
    REQUIRE(f.library.registerFiles({gpFixture()}) == 2);
    REQUIRE(changed.count() == 1);
    REQUIRE(f.library.licks().size() == 2);
    REQUIRE(f.library.current() != nullptr);
    REQUIRE(f.library.current()->name == "Lick 1"); // the first lick of the file that came in
    REQUIRE(f.session.state().lickId == f.library.current()->id);

    // the session shows the lick bar by bar (one slot a bar) and plays it at the tempo on screen
    REQUIRE(f.session.slotList().size() == 2);
    REQUIRE(f.session.slotList().front().name == QStringLiteral("Lick 1"));
    REQUIRE_FALSE(f.session.slotList().front().notes.empty());
    const model::Score score = f.session.buildScore();
    REQUIRE(score.measures.size() == 2);
    REQUIRE(score.initialTempoBpm == f.session.state().tempoBpm);
    REQUIRE(score.measures[0].chords.front().text == "G7");
    REQUIRE(f.session.measureOfSlot(1) == 1);
    REQUIRE(f.session.slotOfMeasure(1) == 1);

    // another start of the app: the folder alone gives the licks back, and the one last practised
    const std::string second =
        f.library.licks()[0].id == f.library.current()->id ? f.library.licks()[1].id : f.library.licks()[0].id;
    RoutineSession later{routine::builtInRoutineDefinition(), lickState(second)};
    const LickLibrary again(f.folder, later);
    REQUIRE(again.licks().size() == 2);
    REQUIRE(again.current() != nullptr);
    REQUIRE(again.current()->id == second);
    REQUIRE(later.buildScore().measures.size() == 1);
}

TEST_CASE("lick library: the lick follows the key being practised and lights the notes that sound")
{
    Fixture f("lick-key");
    REQUIRE(f.library.registerFiles({gpFixture()}) == 2);
    f.session.setCurrentKey(pitchA);
    const model::Score inA = f.session.buildScore();
    REQUIRE(inA.measures[0].chords.front().text == "A7");
    REQUIRE(inA.initialKeySig == model::KeySignature{3, false});

    // stopped: nothing is singled out; playing: what rings at the tick, and nothing past the end
    REQUIRE_FALSE(f.session.playingPositions().has_value());
    f.session.setPlayingTick(0);
    REQUIRE(f.session.playingPositions().has_value());
    REQUIRE(f.session.playingPositions()->empty()); // the phrase opens on a rest: every dot is dashed
    const routine::NoteEvent first = routine::noteEvents(inA).front();
    f.session.setPlayingTick(first.onTick);
    REQUIRE(f.session.playingPositions()->size() == 1);
    REQUIRE(f.session.playingPositions()->front() == theory::StringFret{first.string, first.fret});
    REQUIRE(f.session.playingScalePosition() == theory::StringFret{first.string, first.fret});
    f.session.setPlayingTick(model::Tick{1} << 40);
    REQUIRE(f.session.playingPositions()->empty());
    f.session.setPlayingTick(std::nullopt);
    REQUIRE_FALSE(f.session.playingPositions().has_value());

    // another module has no lick on its board, and the lick is there again on the way back
    f.session.setModule("02");
    REQUIRE(f.session.slotList().size() == 8);
    f.session.setModule("06");
    REQUIRE(f.session.slotList().size() == 2);
}

TEST_CASE("lick library: a file that is not a lick is reported and adds nothing")
{
    Fixture f("lick-refused");
    QSignalSpy failed(&f.library, &LickLibrary::failed);
    REQUIRE(f.library.registerFiles({"notes.txt"}) == 0);
    REQUIRE(failed.count() == 1);
    REQUIRE(f.library.licks().empty());
}

TEST_CASE("lick panel: the empty sentence, then the list with the current lick and its details")
{
    Fixture f("lick-panel");
    const LickPanel panel(f.theme, f.library, LickPanel::Actions{&f.import, &f.remove});
    REQUIRE_FALSE(panel.emptyNote()->isHidden());
    REQUIRE(panel.list()->isHidden());
    REQUIRE_FALSE(f.remove.isEnabled());

    REQUIRE(f.library.registerFiles({gpFixture()}) == 2);
    REQUIRE(panel.emptyNote()->isHidden());
    REQUIRE(panel.list()->count() == 2);
    REQUIRE(f.remove.isEnabled());
    REQUIRE(panel.list()->currentItem() != nullptr);
    REQUIRE(panel.list()->currentItem()->text().startsWith(QStringLiteral("Lick 1 · G")));
    REQUIRE(panel.nameEdit()->text() == QStringLiteral("Lick 1"));
    REQUIRE(panel.inferredNote()->isHidden()); // the file wrote its key signature

    // the other lick: its key came from the notes
    const int other = panel.list()->currentRow() == 0 ? 1 : 0;
    panel.list()->setCurrentRow(other);
    REQUIRE(f.library.current()->name == "CopyCoach fixture 2");
    REQUIRE(panel.nameEdit()->text() == QStringLiteral("CopyCoach fixture 2"));
    REQUIRE_FALSE(panel.inferredNote()->isHidden());
    REQUIRE(f.session.buildScore().measures.size() == 1);
}

TEST_CASE("lick panel: name, genre and key are saved; the genre filter lists by genre; remove takes the next")
{
    Fixture f("lick-panel-edit");
    const LickPanel panel(f.theme, f.library, LickPanel::Actions{&f.import, &f.remove});
    REQUIRE(f.library.registerFiles({gpFixture()}) == 2);
    const std::string id = f.library.current()->id;

    panel.nameEdit()->setText(QStringLiteral("Blues turnaround"));
    emit panel.nameEdit()->editingFinished();
    panel.genreEdit()->setText(QStringLiteral("Blues"));
    emit panel.genreEdit()->editingFinished();
    const int aMinor = panel.keyBox()->findData(static_cast<int>(pitchA) + 12);
    REQUIRE(aMinor >= 0);
    panel.keyBox()->setCurrentIndex(aMinor);
    emit panel.keyBox()->activated(aMinor);

    RoutineSession later{routine::builtInRoutineDefinition(), lickState(id)};
    const LickLibrary again(f.folder, later); // from the folder: the edits were written
    REQUIRE(again.current()->name == "Blues turnaround");
    REQUIRE(again.current()->genre == "Blues");
    REQUIRE(again.current()->key.tonic == pitchA);
    REQUIRE(again.current()->key.minor);
    REQUIRE_FALSE(again.current()->key.inferred);
    REQUIRE(f.session.slotList().front().name == QStringLiteral("Blues turnaround"));

    // 전체 + the one genre in use; choosing it lists that genre (and the current lick, whatever its genre)
    REQUIRE(panel.genreFilter()->count() == 2);
    panel.genreFilter()->setCurrentIndex(1);
    emit panel.genreFilter()->activated(1);
    REQUIRE(panel.list()->count() == 1);
    panel.genreFilter()->setCurrentIndex(0);
    emit panel.genreFilter()->activated(0);
    REQUIRE(panel.list()->count() == 2);

    f.library.removeCurrent();
    REQUIRE(f.library.licks().size() == 1);
    REQUIRE(f.library.current() != nullptr);
    REQUIRE(f.library.current()->id != id);
    REQUIRE(panel.list()->count() == 1);
    f.library.removeCurrent();
    REQUIRE(f.library.current() == nullptr);
    REQUIRE(f.session.slotList().empty());
    REQUIRE_FALSE(panel.emptyNote()->isHidden());
    REQUIRE(std::filesystem::is_empty(f.folder / "files"));
}

TEST_CASE("lick board: the bar being played stands out, the next bar is faint, and the whole lick is a choice")
{
    // User 2026-12-12 (sample A of docs/ui/mockups/routine-lick-board.html): every position of the phrase at once
    // was nothing to practise from.
    Fixture f("lick-board");
    Settings settings(f.folder / "settings");
    // two bars in the session's key: the second keeps one position of the first and goes to two new ones
    model::ScoreSpec spec;
    spec.measures = {
        model::MeasureSpec{{{model::Dur::Quarter, {{3, 7}}},
                            {model::Dur::Quarter, {{3, 5}}},
                            {model::Dur::Quarter, {{4, 7}}},
                            {model::Dur::Quarter, {{3, 5}}}}},
        model::MeasureSpec{
            {{model::Dur::Quarter, {{3, 5}}}, {model::Dur::Quarter, {{2, 5}}}, {model::Dur::Half, {{2, 8}}}}}};
    model::IdGenerator ids = model::IdGenerator::seeded(1);
    routine::Lick lick;
    lick.id = "test";
    lick.name = "Two bars";
    lick.key = routine::LickKey{pitchG, false, false};
    lick.score = model::buildScore(spec, ids);
    f.session.setLick(lick);
    const InstrumentPanel panel(f.theme, settings, f.session);
    const std::vector<Slot> &bars = f.session.slotList();
    REQUIRE(bars.size() == 2);
    const auto inBar = [&bars](std::size_t bar, theory::StringFret position) {
        return std::ranges::find(bars[bar].notes, position, &SlotNote::position) != bars[bar].notes.end();
    };
    const auto strong = [&panel] {
        return std::ranges::count(panel.fretboard()->scene().dots, false, &FretDot::faint);
    };
    const auto faint = [&panel] {
        return std::ranges::count(panel.fretboard()->scene().dots, true, &FretDot::faint);
    };
    const auto onlyInSecond = std::ranges::count_if(bars[1].notes, [&inBar](const SlotNote &note) {
        return !inBar(0, note.position);
    });
    REQUIRE(bars[0].notes.size() == 3); // a position the bar comes back to is one dot
    REQUIRE(onlyInSecond == 2);

    // bar 1 selected: its positions as dots, the second bar's new positions small and hollow
    REQUIRE(f.session.selectedSlot() == 0);
    REQUIRE(strong() == std::ssize(bars[0].notes));
    REQUIRE(faint() == onlyInSecond);
    for (const FretDot &dot : panel.fretboard()->scene().dots) {
        REQUIRE(inBar(dot.faint ? 1 : 0, dot.position));
    }

    // bar 2 (a click on it in the score selects the slot): its own positions; the preview wraps to bar 1
    f.session.setSelectedSlot(1);
    REQUIRE(strong() == std::ssize(bars[1].notes));
    for (const FretDot &dot : panel.fretboard()->scene().dots) {
        REQUIRE(inBar(dot.faint ? 0 : 1, dot.position));
    }

    // while it plays the board follows the bar that sounds
    f.session.setPlayingMeasure(0);
    REQUIRE(strong() == std::ssize(bars[0].notes));
    f.session.setPlayingMeasure(-1);

    // 전체: every position of the lick once, nothing faint
    settings.setValue(setting::Key::ViewLickBoard, QStringLiteral("all"));
    REQUIRE(faint() == 0);
    REQUIRE(strong() == std::ssize(bars[0].notes) + onlyInSecond);
    settings.setValue(setting::Key::ViewLickBoard, QStringLiteral("bar"));
    REQUIRE(faint() > 0);
}

TEST_CASE("rhythm library: a registered page is patterns; the mode gives the notes and the feel the swing")
{
    // docs/features/rhythm.md: module 07 over its own folder, in the lick's shape
    Fixture f("rhythm-library");
    routine::RoutineState state;
    state.moduleId = "07";
    state.modeId = "one-note";
    state.currentKey = pitchG;
    RoutineSession session{routine::builtInRoutineDefinition(), state};
    LickLibrary rhythms(f.folder, session, routine::PhraseKind::Rhythm);
    REQUIRE(session.slotList().empty());
    REQUIRE(session.onRhythm());
    REQUIRE(session.onPhrase());
    REQUIRE_FALSE(session.onLick());

    REQUIRE(rhythms.registerFiles({gpFixture()}) == 1); // the fixture's four bars are one pattern
    REQUIRE(rhythms.current() != nullptr);
    REQUIRE(session.state().rhythmId == rhythms.current()->id);
    REQUIRE(session.phrase(routine::PhraseKind::Lick) == nullptr); // the lick module's content is another matter
    REQUIRE(session.slotList().size() == 4); // one slot a bar
    const auto pitchClasses = [&session] {
        std::set<theory::PitchClass> classes;
        for (const routine::NoteEvent &event : routine::noteEvents(session.buildScore())) {
            classes.insert(theory::pitchClassOf(event.pitch));
        }
        return classes;
    };
    REQUIRE(pitchClasses() == std::set<theory::PitchClass>{pitchG}); // one note: the tonic of the key practised
    const model::Score oneNote = session.buildScore();
    // the feel starts as the file wrote it (the fixture has a triplet feel) and is the user's to overrule
    REQUIRE(oneNote.initialSwingRatio == routine::tripletSwing);
    REQUIRE(session.state().options.at("feel") == "swing"); // and that is the one selected
    session.setOption("feel", "straight");
    REQUIRE(session.buildScore().initialSwingRatio == model::straightSwing);
    session.setOption("feel", "swing");
    REQUIRE(oneNote.initialTempoBpm == session.state().tempoBpm);

    session.setMode("scale");
    REQUIRE(pitchClasses().size() > 3); // the same rhythm up the scale
    const model::Score scale = session.buildScore();
    for (std::size_t m = 0; m < scale.measures.size(); ++m) { // the rhythm did not change
        REQUIRE(scale.measures[m].beats.size() == oneNote.measures[m].beats.size());
    }
    session.setMode("chord-tone");
    for (const theory::PitchClass pitch : pitchClasses()) {
        const int above = theory::wrapPitchClass(pitch - pitchG);
        REQUIRE((above == 0 || above == 4 || above == 7 || above == 11));
    }
    REQUIRE(session.state().options.at("feel") == "swing"); // the feel is the module's: this mode has it too
    REQUIRE(session.buildScore().initialSwingRatio > model::straightSwing);
    session.setOption("feel", "straight");
    session.setMode("one-note");
    REQUIRE(session.state().options.at("feel") == "straight");
    session.setMode("chord-tone");
    session.setCurrentKey(pitchA);
    REQUIRE(pitchClasses().contains(pitchA));

    // the list: the pattern by its name and topic, no key to set
    QAction import(nullptr);
    QAction remove(nullptr);
    const LickPanel panel(f.theme, rhythms, LickPanel::Actions{&import, &remove});
    REQUIRE(panel.list()->count() == 1);
    REQUIRE(panel.list()->item(0)->text() == QStringLiteral("Lick 1 · CopyCoach fixture"));
    REQUIRE(panel.keyBox()->isHidden());
    REQUIRE(panel.genreFilter()->count() == 2); // 전체 + the page's topic

    // another start: the folder gives the pattern back
    routine::RoutineState again = state;
    again.rhythmId = rhythms.current()->id;
    RoutineSession later{routine::builtInRoutineDefinition(), again};
    const LickLibrary reopened(f.folder, later, routine::PhraseKind::Rhythm);
    REQUIRE(reopened.current() != nullptr);
    REQUIRE(later.slotList().size() == 4);
}

TEST_CASE("rhythm list: chapters and pages come in the book's order, and pages of one name are numbered")
{
    // user 2026-12-17: "같은 이름이면 1 2 3 이렇게 순서대로", in the whole list and under a chapter alike
    Fixture f("rhythm-order");
    const auto shipped = f.folder / "shipped";
    std::filesystem::create_directories(shipped);
    std::ofstream(shipped / "001.txt") << "chapter: Zeta\ntitle: Eighths\n1: w\n";
    std::ofstream(shipped / "002.txt") << "chapter: Zeta\ntitle: Rests\n2: w\n";
    std::ofstream(shipped / "003.txt") << "chapter: Zeta\ntitle: Eighths\n3: w\n";
    std::ofstream(shipped / "004.txt") << "chapter: Alpha\ntitle: Eighths\n10: w\n";
    std::ofstream(shipped / "005.txt") << "chapter: Alpha\ntitle: Ties\n11: w\n";
    routine::RoutineState state;
    state.moduleId = "07";
    state.modeId = "one-note";
    RoutineSession session{routine::builtInRoutineDefinition(), state};
    LickLibrary rhythms(f.folder / "user", session, routine::PhraseKind::Rhythm);
    rhythms.addBuiltIn(shipped);
    QAction import(nullptr);
    QAction remove(nullptr);
    const LickPanel panel(f.theme, rhythms, LickPanel::Actions{&import, &remove});
    const auto rows = [&panel] {
        QStringList texts;
        for (int row = 0; row < panel.list()->count(); ++row) {
            texts.push_back(panel.list()->item(row)->text());
        }
        return texts;
    };
    // the whole list: the book's order, the three pages called Eighths told apart by 1 2 3
    REQUIRE(rows()
            == QStringList{QStringLiteral("Eighths 1"),
                           QStringLiteral("Rests"),
                           QStringLiteral("Eighths 2"),
                           QStringLiteral("Eighths 3"),
                           QStringLiteral("Ties")});
    // the chapters to choose from: as they come, not by the alphabet
    REQUIRE(panel.genreFilter()->itemText(1) == QStringLiteral("Zeta"));
    REQUIRE(panel.genreFilter()->itemText(2) == QStringLiteral("Alpha"));
    // under a chapter: its pages only, in order; the page being practised (of the other chapter) is not put in
    panel.genreFilter()->setCurrentIndex(2);
    emit panel.genreFilter()->activated(2);
    REQUIRE(rows() == QStringList{QStringLiteral("Eighths 3"), QStringLiteral("Ties")});
    panel.genreFilter()->setCurrentIndex(1);
    emit panel.genreFilter()->activated(1);
    REQUIRE(rows() == QStringList{QStringLiteral("Eighths 1"), QStringLiteral("Rests"), QStringLiteral("Eighths 2")});
    REQUIRE(session.phrase(routine::PhraseKind::Rhythm)->name == "Eighths 1"); // the head line says the same
}

TEST_CASE("rhythm picks: a pattern in another meter is not picked with the others")
{
    // user 2026-12-16 "제안대로": patterns are mixed across pages only within one meter (rhythm.md section 21)
    Fixture f("rhythm-picks-meter");
    const auto shipped = f.folder / "shipped";
    std::filesystem::create_directories(shipped);
    std::ofstream(shipped / "001.txt") << "chapter: A\ntitle: Four\n1: w\n2: h h\n";
    std::ofstream(shipped / "002.txt") << "chapter: A\ntitle: Three\nmeter: 3/4\n3: h.\n4: q q q\n";
    routine::RoutineState state;
    state.moduleId = "07";
    state.modeId = "one-note";
    RoutineSession session{routine::builtInRoutineDefinition(), state};
    LickLibrary rhythms(f.folder / "user", session, routine::PhraseKind::Rhythm);
    rhythms.addBuiltIn(shipped);
    QSignalSpy refused(&session, &RoutineSession::pickRefused);
    session.togglePattern("1");
    rhythms.select("builtin-3");
    session.togglePattern("3"); // 3/4 beside a 4/4 pattern
    REQUIRE(refused.count() == 1);
    REQUIRE(session.pickedPatterns() == std::vector<std::string>{"1"});
    session.pickPatternsThrough("4"); // Shift is refused the same way
    REQUIRE(refused.count() == 2);
    REQUIRE(session.pickedPatterns() == std::vector<std::string>{"1"});
    session.clearPickedPatterns();
    session.togglePattern("3"); // alone, or with its own kind, it is picked
    session.pickPatternsThrough("4");
    REQUIRE(session.pickedPatterns() == std::vector<std::string>{"3", "4"});
    REQUIRE(refused.count() == 2);
    session.setShowingPicked(true);
    REQUIRE(session.buildScore().initialTimeSig == model::TimeSignature{3, 4});
}

TEST_CASE("rhythm library: the app's own pages are there without registering, and are not the user's to change")
{
    // user 2026-12-15: the rhythms come with the program (rhythm.md section 16); 2026-12-16: a page at a time,
    // listed by its topic
    Fixture f("rhythm-builtin");
    const auto shipped = f.folder / "shipped";
    std::filesystem::create_directories(shipped);
    std::ofstream(shipped / "001.txt") << "chapter: Basics\ntitle: Quarters\n2: q q q q | h h\n10: w | w\n";
    std::ofstream(shipped / "002.txt") << "title: Broken\n3: q q q\n"; // does not add up: left out, reported
    std::ofstream(shipped / "003.txt") << "chapter: Basics\ntitle: Halves\nfeel: 11 swing\n11: h h\n";
    routine::RoutineState state;
    state.moduleId = "07";
    state.modeId = "scale";
    state.rhythmId = "builtin-10"; // written while a pattern was the unit: the page that holds 10
    RoutineSession session{routine::builtInRoutineDefinition(), state};
    LickLibrary rhythms(f.folder / "user", session, routine::PhraseKind::Rhythm);
    QSignalSpy failed(&rhythms, &LickLibrary::failed);
    rhythms.addBuiltIn(shipped);
    REQUIRE(failed.count() == 1);
    REQUIRE(rhythms.licks().size() == 2);
    REQUIRE(rhythms.current() != nullptr);
    REQUIRE(rhythms.current()->id == "builtin-2");
    REQUIRE(rhythms.current()->name == "Quarters");
    REQUIRE(session.slotList().size() == 4); // the page's four bars, playable at once
    REQUIRE(LickLibrary::isBuiltIn(*rhythms.current()));
    // each pattern of the page starts the scale again: bar 3 (pattern 10) begins on the note bar 1 began on
    const model::Score played = session.buildScore();
    REQUIRE(played.sections.size() == 2);
    REQUIRE(played.measures[2].beats.front().notes.front().fret == played.measures[0].beats.front().notes.front().fret);
    REQUIRE(played.measures[2].beats.front().notes.front().string
            == played.measures[0].beats.front().notes.front().string);

    QAction import(nullptr);
    QAction remove(nullptr);
    const LickPanel panel(f.theme, rhythms, LickPanel::Actions{&import, &remove});
    REQUIRE(panel.list()->count() == 2);
    REQUIRE(panel.list()->item(0)->text() == QStringLiteral("Quarters")); // the topic alone: no numbers
    REQUIRE(panel.list()->item(1)->text() == QStringLiteral("Halves"));
    REQUIRE(panel.genreFilter()->findText(QStringLiteral("Basics")) >= 0); // the chapters are what the list filters by
    REQUIRE_FALSE(remove.isEnabled());
    REQUIRE(panel.nameEdit()->isReadOnly());
    REQUIRE(panel.nameEdit()->parentWidget()->isHidden()); // nothing to edit on a page of the app's

    // picked patterns: the session plays them alone
    QSignalSpy picked(&session, &RoutineSession::pickedPatternsChanged);
    session.togglePattern("10");
    REQUIRE(session.playScore().measures.size() == 2); // pattern 10's two bars of the page's four
    REQUIRE(session.buildScore().measures.size() == 4);
    session.setPlayingMeasure(1); // the engine's second bar is the page's fourth
    REQUIRE(session.playingSlot() == 3);
    session.setPlayingMeasure(-1);
    REQUIRE(session.playTickOfSlot(2) == std::optional<model::Tick>(0));
    session.pickPatternsThrough("2"); // back to the first: both, by number
    REQUIRE(session.pickedPatterns() == std::vector<std::string>{"2", "10"});
    REQUIRE(session.playScore().measures.size() == 4);
    REQUIRE(picked.count() == 2);

    // another page: the picks stay, and that page, with none of its own picked, is played whole
    rhythms.select("builtin-11");
    REQUIRE(session.pickedPatterns().size() == 2);
    REQUIRE(session.pickedOnPage().empty());
    REQUIRE_FALSE(session.playTickOfSlot(0).has_value());
    REQUIRE(session.playScore().measures.size() == 1);
    session.togglePattern("11"); // one of this page too
    REQUIRE(session.pickedPatterns() == std::vector<std::string>{"2", "10", "11"});
    REQUIRE(session.pickedOnPage() == std::vector<std::string>{"11"});
    // the picked together: one page of three patterns from two pages, each with its own feel
    session.setShowingPicked(true);
    REQUIRE(session.showingPicked());
    const model::Score together = session.buildScore();
    REQUIRE(together.measures.size() == 5);
    REQUIRE(together.sections.size() == 3);
    REQUIRE(together.sections[2].letter == "11");
    REQUIRE(together.swingAt(0) == model::straightSwing);
    REQUIRE(together.swingAt(4) == routine::tripletSwing); // pattern 11 is marked swing on its page
    REQUIRE(session.playScore().measures.size() == 5); // all of what is shown is played
    REQUIRE(session.pickedOnPage().empty()); // nothing to mark: every line is a picked one
    session.pickSection(0, false); // a click on the first number takes it out
    REQUIRE(session.pickedPatterns() == std::vector<std::string>{"10", "11"});
    REQUIRE(session.buildScore().measures.size() == 3);
    rhythms.select("builtin-2"); // choosing a page shows that page
    REQUIRE_FALSE(session.showingPicked());
    REQUIRE(session.buildScore().measures.size() == 4);
    REQUIRE(session.pickedOnPage() == std::vector<std::string>{"10"});
    session.clearPickedPatterns();
    session.setShowingPicked(true); // nothing picked: stays the page
    REQUIRE_FALSE(session.showingPicked());
    rhythms.removeCurrent();
    rhythms.setName(QStringLiteral("mine"));
    REQUIRE(rhythms.licks().size() == 2);
    REQUIRE(rhythms.current()->name == "Quarters");
    REQUIRE_FALSE(std::filesystem::exists(f.folder / "user")); // nothing of the app's is written to the user's folder

    // a page marked swing: that feel is the one selected, its patterns say "Swing feel", and it is swung until the
    // user says otherwise; another page brings its own feel back
    rhythms.select("builtin-11");
    REQUIRE(session.state().options.at("feel") == "swing");
    REQUIRE(session.buildScore().initialSwingRatio > model::straightSwing);
    REQUIRE(session.buildScore().sections.front().name == "Swing feel");
    session.setOption("feel", "straight");
    REQUIRE(session.buildScore().initialSwingRatio == model::straightSwing);
    REQUIRE(session.buildScore().sections.front().name.empty());
    rhythms.select("builtin-2");
    REQUIRE(session.state().options.at("feel") == "straight"); // page 2 has no mark
    REQUIRE(session.buildScore().sections.front().name.empty());
    session.setOption("feel", "swing"); // by hand: every pattern of the page
    REQUIRE(session.buildScore().sections.back().name == "Swing feel");
    rhythms.select("builtin-11");
    rhythms.select("builtin-2");
    REQUIRE(session.state().options.at("feel") == "straight"); // chosen again: as marked again
    REQUIRE(rhythms.licks().size() == 2);

    // the user's own registered patterns stand beside them and stay editable
    REQUIRE(rhythms.registerFiles({gpFixture()}) == 1);
    REQUIRE(rhythms.licks().size() == 3);
    REQUIRE_FALSE(LickLibrary::isBuiltIn(*rhythms.current()));
    REQUIRE(remove.isEnabled());
    REQUIRE_FALSE(panel.nameEdit()->isReadOnly());
    REQUIRE_FALSE(panel.nameEdit()->parentWidget()->isHidden());
    rhythms.removeCurrent();
    REQUIRE(rhythms.licks().size() == 2);
}
