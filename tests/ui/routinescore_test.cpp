// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
// The routine timeline as a line of music (user 2026-11-29, mockup A): the engine's score with one chord symbol
// per slot, notation or TAB per view.routine-staff, the playhead line on the selected slot while stopped, a
// click selecting the slot and a double click asking to seek. A screenshot lands in <build>/shots/.
#include "core/model/locate.h"
#include "core/routine/definition.h"
#include "core/routine/rhythmtext.h"
#include "core/routine/state.h"
#include "core/theory/pitch.h"
#include "generated/settingkeys.h"
#include "ui/routine/chordballoon.h"
#include "ui/routine/chordlegend.h"
#include "ui/routine/routinescore.h"
#include "ui/routine/routinesession.h"
#include "ui/score/scoredocument.h"
#include "ui/score/scoreview.h"
#include "ui/shell/apppaths.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <array>
#include <filesystem>
#include <set>
#include <string>

using namespace cc;
using namespace cc::ui;

namespace
{

routine::RoutineState loopState()
{
    routine::RoutineState state;
    state.moduleId = "02";
    state.modeId = "diatonic-loop";
    return state;
}

struct Fixture {
    std::filesystem::path userDir = std::filesystem::temp_directory_path() / "copycoach-tests" / "routinescore";
    AppPaths paths{std::filesystem::path(CC_DATA_DIR),
                   std::filesystem::path(CC_SOUND_DIR),
                   userDir,
                   std::filesystem::path(CC_VEROVIO_DATA_DIR)};
    Settings settings{userDir};
    Theme theme;
    RoutineSession session{routine::builtInRoutineDefinition(), loopState()};

    Fixture()
    {
        std::filesystem::create_directories(userDir);
        REQUIRE(theme.load(paths.theme(true)));
    }
};

constexpr int stripWidth = 1588; // the central area of a 1080p window

QPoint centreOfMeasure(ScoreView &view, const model::Score &score, std::size_t measure)
{
    const auto box = view.rectFor("m-" + score.measures[measure].id);
    REQUIRE(box.has_value());
    return box.value_or(QRectF()).center().toPoint();
}

} // namespace

TEST_CASE("routine score strip: the loop's bars carry their chord symbols, the line stands on the selected slot")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    ScoreView &view = *strip.view();
    REQUIRE(view.hasScore());
    const model::Score &score = view.score();
    const std::vector<Slot> &slotList = f.session.slotList();
    REQUIRE(slotList.size() == 8);
    for (std::size_t i = 0; i < slotList.size(); ++i) {
        const auto measure = static_cast<std::size_t>(f.session.measureOfSlot(static_cast<int>(i)));
        REQUIRE(score.measures[measure].chords.size() == 1);
        REQUIRE(score.measures[measure].chords.front().text == slotList[i].name.toStdString());
    }
    // notation only by default: no TAB staff, no brace
    REQUIRE_FALSE(strip.tabShown());
    REQUIRE_FALSE(view.document().mei().contains("tab.guitar"));
    REQUIRE(view.document().mei().contains("shape=\"G\""));
    // one strip, as tall as its page, no scroll bars
    REQUIRE(strip.height() > 60);
    REQUIRE(strip.height() < 400);
    REQUIRE(view.verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff);
    // stopped: the playhead line marks the selected slot's first bar
    f.session.setSelectedSlot(2);
    REQUIRE(view.session().playheadTick
            == score.measureStartTick(static_cast<std::size_t>(f.session.measureOfSlot(2))));
    strip.setPlayheadTick(score.measureStartTick(5) + 10);
    REQUIRE(view.session().playheadTick == score.measureStartTick(5) + 10);
    strip.setPlayheadTick(std::nullopt);
    REQUIRE(view.session().playheadTick
            == score.measureStartTick(static_cast<std::size_t>(f.session.measureOfSlot(2))));

    // click = select and seek into that bar (user 2026-12-06); no editor cursor, no focus
    QSignalSpy seeks(&strip, &RoutineScoreStrip::seekRequested);
    const auto thirdMeasure = static_cast<std::size_t>(f.session.measureOfSlot(3));
    const QPoint third = centreOfMeasure(view, score, thirdMeasure);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, third);
    REQUIRE(f.session.selectedSlot() == 3);
    REQUIRE_FALSE(view.beatCursor().has_value());
    REQUIRE(view.focusPolicy() == Qt::NoFocus);
    REQUIRE(seeks.count() == 1);
    const auto sought = seeks.first().first().toLongLong();
    REQUIRE(sought >= score.measureStartTick(thirdMeasure));
    REQUIRE(sought < score.measureStartTick(thirdMeasure + 1));

    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-notation.png"))));
}

TEST_CASE("routine score strip: the tab view switches the staff and a scale run names itself once")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("tab"));
    REQUIRE(strip.tabShown());
    const std::string &mei = strip.view()->document().mei();
    REQUIRE(mei.contains("tab.guitar"));
    REQUIRE_FALSE(mei.contains("shape=\"G\""));
    REQUIRE(strip.view()->rectFor("b-" + strip.view()->score().measures[0].beats[0].id).has_value());
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-tab.png"))));

    // both staves as one system (user 2026-12-11): the notation staff over the TAB staff
    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("both"));
    REQUIRE_FALSE(strip.tabShown());
    REQUIRE(strip.view()->document().mei().contains("tab.guitar"));
    REQUIRE(strip.view()->document().mei().contains("shape=\"G\""));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-both.png"))));

    f.settings.setValue(setting::Key::ViewRoutineStaff, QStringLiteral("notation"));
    f.session.setModule("01"); // the scale run: one caption on its first bar, nothing on the rest
    QTest::qWait(20);
    const model::Score &score = strip.view()->score();
    REQUIRE(score.measures.size() > 1);
    REQUIRE(score.measures[0].chords.size() == 1);
    REQUIRE(score.measures[0].chords.front().text == f.session.slotList().front().name.toStdString());
    REQUIRE(score.measures[1].chords.empty());
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-scale.png"))));
}

// User 2026-12-03 "타브로 했을 때 아래가 잘리는데": TAB with Arp wrapped to a second row at the 1280 px window and the
// strip grew past the card. Every module, staff and style stays on one row (one page, the last bar inside the
// width), the drawing inside the engraved height, at the 1080p and the 1280 px strip widths.
TEST_CASE("routine score strip: every bar stays on one row and inside the strip's height")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.show();
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    for (const char *module : {"02", "01"}) {
        f.session.setModule(module);
        for (const int width : {stripWidth, 880}) { // 880: the card at the 1280 px window with the inspector
            strip.resize(width, 300);
            for (const auto style : {routine::PlaybackStyle::Chord, routine::PlaybackStyle::Arp}) {
                f.session.setPlaybackStyle(style);
                for (const char *staff : {"notation", "tab"}) {
                    f.settings.setValue(setting::Key::ViewRoutineStaff, QString::fromLatin1(staff));
                    QTest::qWait(20);
                    ScoreView &view = *strip.view();
                    ScoreDocument &document = view.document();
                    INFO("module " << module << " width " << width << " style " << static_cast<int>(style) << " staff "
                                   << staff);
                    REQUIRE(document.pageCount() == 1);
                    const ScoreDocument::Page &page = document.page(0);
                    CHECK(page.picture.boundingRect().bottom() <= page.sizePx.height());
                    const QRectF lastBar =
                        view.rectFor("m-" + view.score().measures.back().id).value_or(QRectF(0, 0, 1e9, 1e9));
                    CHECK(lastBar.right() <= width);
                    CHECK(lastBar.bottom() <= strip.height());
                    const QString name = QStringLiteral("routine-score-%1-%2-%3-%4.png")
                                             .arg(QString::fromLatin1(module))
                                             .arg(width)
                                             .arg(style == routine::PlaybackStyle::Arp ? "arp" : "chord")
                                             .arg(QString::fromLatin1(staff));
                    REQUIRE(strip.grab().save(shots.filePath(name)));
                }
            }
        }
    }
}

// User 2026-12-05 (request 4): the fingering that the session-view mockup kept on its module line shows on
// mouse-over of the score. The pointer on a chord name raises the balloon with that slot's name, roman numeral,
// string, the upper four and the next chord; off the names it hides; a rebuild hides it too.
TEST_CASE("routine score strip: the pointer over a chord name raises the chord balloon, off it hides it")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    ScoreView &view = *strip.view();
    const model::Score &score = view.score();
    const std::vector<Slot> &slotList = f.session.slotList();
    REQUIRE(strip.balloon() == nullptr); // made on first use
    const auto measure = static_cast<std::size_t>(f.session.measureOfSlot(1));
    const auto nameBox = view.rectFor("h-" + score.measures[measure].chords.front().id);
    REQUIRE(nameBox.has_value());
    const QRectF name = nameBox.value_or(QRectF());
    strip.hoverAt(name.center().toPoint());
    REQUIRE(strip.balloon() != nullptr);
    REQUIRE(strip.balloon()->isVisible());
    REQUIRE(strip.balloon()->title() == slotList[1].name);
    REQUIRE(strip.balloon()->detail().contains(slotList[1].roman));
    REQUIRE(strip.balloon()->detail().contains(slotList[1].rootString));
    REQUIRE(strip.balloon()->detail().contains(QStringLiteral("다음 ") + slotList[2].name));
    // its tail points at the name (a bare strip has no room above, so the shell's window keeps it over the board)
    REQUIRE(strip.balloon()->geometry().left() <= name.center().x());
    REQUIRE(strip.balloon()->geometry().right() >= name.center().x());
    // the upper four read as drop 2 once the root is hidden (spec 2.4), as the board's head row did before
    f.session.setOption("upper", "on");
    QTest::qWait(20);
    strip.hoverAt(name.center().toPoint());
    REQUIRE(strip.balloon()->detail().contains(QStringLiteral("윗 4음 ")));
    f.settings.setValue(setting::Key::ViewFretboardRoot, nlohmann::json("hide"));
    strip.hoverAt(name.center().toPoint());
    REQUIRE(strip.balloon()->detail().contains(QStringLiteral("드롭 2 = ")));
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-balloon.png"))));
    // between the names (a bar's notes) nothing shows; a new score hides it
    strip.hoverAt(centreOfMeasure(view, score, measure));
    REQUIRE_FALSE(strip.balloon()->isVisible());
    strip.hoverAt(name.center().toPoint());
    REQUIRE(strip.balloon()->isVisible());
    f.session.setModule("01");
    REQUIRE_FALSE(strip.balloon()->isVisible());
}

// User 2026-12-06 "악보/타브에서 현재 playhead의 위치가 적절하지 않아": shots of the line at the start, the second
// and the third beat of the second slot, Chord and Arp, notation and TAB, for eyes (routine-playhead-*.png).
TEST_CASE("routine score strip: renders the playhead at beats of a slot in every staff and style")
{
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    // the loop's chords and arpeggio, then the scale's eighth notes (user 2026-12-06: the line sat left of the clef)
    const std::array<std::pair<const char *, routine::PlaybackStyle>, 3> cases{{{"02", routine::PlaybackStyle::Chord},
                                                                                {"02", routine::PlaybackStyle::Arp},
                                                                                {"01", routine::PlaybackStyle::Arp}}};
    for (const auto &[module, style] : cases) {
        f.session.setModule(module);
        f.session.setPlaybackStyle(style);
        for (const char *staff : {"notation", "tab"}) {
            f.settings.setValue(setting::Key::ViewRoutineStaff, QString::fromLatin1(staff));
            QTest::qWait(60);
            const model::Score &score = strip.view()->score();
            REQUIRE_FALSE(score.measures.empty());
            const model::Tick start = score.measureStartTick(0); // the first bar: clef and time signature before it
            int shot = 0;
            for (const model::Tick tick :
                 {start, start + (theory::ticksPerQuarter / 2), start + theory::ticksPerQuarter}) {
                strip.setPlayheadTick(tick);
                QTest::qWait(20);
                const QString name = QStringLiteral("routine-playhead-%1-%2-%3-%4.png")
                                         .arg(module, style == routine::PlaybackStyle::Arp ? "arp" : "chord", staff)
                                         .arg(shot++);
                REQUIRE(strip.grab().save(shots.filePath(name)));
            }
            strip.setPlayheadTick(std::nullopt);
        }
    }
}

// User 2026-12-06 "악보의 음표를 누르면 플레이헤드가 해당 음표로 이동": a click on the third note of a bar asks for
// that note's tick, not the bar's start.
TEST_CASE("routine score strip: a click on a note seeks to that note's tick")
{
    Fixture f;
    f.session.setModule("01");
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    ScoreView &view = *strip.view();
    const model::Score &score = view.score();
    REQUIRE(score.measures.size() > 1);
    const model::Measure &bar = score.measures[1];
    REQUIRE(bar.beats.size() > 2);
    const model::Beat &beat = bar.beats[2];
    REQUIRE_FALSE(beat.notes.empty());
    const auto box = view.rectFor("ns-" + beat.notes.front().id);
    REQUIRE(box.has_value());
    QSignalSpy seeks(&strip, &RoutineScoreStrip::seekRequested);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, box->center().toPoint());
    REQUIRE(seeks.count() == 1);
    REQUIRE(seeks.first().first().toLongLong() == score.measureStartTick(1) + beat.tick);
    REQUIRE(f.session.selectedSlot() == f.session.slotOfMeasure(1));
    // beside the note, in the staff lines: the nearest note, not the bar's first (user 2026-12-06)
    const QPoint beside(static_cast<int>(box->right()) + 3,
                        static_cast<int>(view.rectFor("m-" + bar.id)->center().y()));
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, beside);
    REQUIRE(seeks.count() == 2);
    REQUIRE(seeks.last().first().toLongLong() == score.measureStartTick(1) + beat.tick);
}

// User 2026-12-07 "코드 기호 ♭": in B♭ the chord names on the staff carry the flat sign (the model keeps "Bb").
TEST_CASE("routine score strip: a flat key prints its chord symbols with the flat sign (shot)")
{
    Fixture f;
    f.session.setModule("02");
    f.session.setCurrentKey(10); // B♭
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(50);
    const model::Score &score = strip.view()->score();
    REQUIRE_FALSE(score.measures.empty());
    REQUIRE_FALSE(score.measures[0].chords.empty());
    // the strip's model carries the slot's screen name (never saved); the copy model keeps ASCII (meiwriter golden)
    REQUIRE(score.measures[0].chords[0].text == "B♭maj7");
    REQUIRE(f.session.slotList()[0].name == QStringLiteral("B♭maj7"));
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-flat-key.png"))));
}

// User 2026-12-07 "마디 끝날 때 멈췄다가 다음 마디에서 시작": the playhead must keep moving across every barline, not
// freeze at the last beat of a measure (that froze when the next beat was on another system; the strip is one
// system, so this checks the slide stays monotonic and never plateaus for a whole beat).
TEST_CASE("routine score strip: the playhead slides across barlines without stalling")
{
    Fixture f;
    f.session.setModule("02");
    f.session.setPlaybackStyle(routine::PlaybackStyle::Arp);
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(60);
    ScoreView &view = *strip.view();
    const model::Score &score = view.score();
    const QColor playhead = f.theme.color(theme::Token::PlayheadColor);
    const auto columnOf = [&](const QImage &img) {
        for (int x = 0; x < img.width(); ++x) {
            int hits = 0;
            for (int y = 0; y < img.height(); ++y) {
                const QColor p = img.pixelColor(x, y);
                if (std::abs(p.red() - playhead.red()) <= 64 && std::abs(p.green() - playhead.green()) <= 64
                    && std::abs(p.blue() - playhead.blue()) <= 64) {
                    ++hits;
                }
            }
            if (hits > 20) {
                return x;
            }
        }
        return -1;
    };
    const model::Tick total = score.measureStartTick(score.measures.size());
    const model::Tick step = 160;
    int prev = -1;
    int plateau = 0;
    for (model::Tick t = 0; t < total; t += step) {
        strip.setPlayheadTick(t);
        QTest::qWait(3);
        const int col = columnOf(view.grab().toImage());
        if (col < 0) {
            continue;
        }
        REQUIRE(col >= prev - 2); // never jumps back across a barline
        plateau = (prev >= 0 && std::abs(col - prev) <= 1) ? plateau + 1 : 0;
        REQUIRE(plateau <= 3); // 160-tick steps: a whole-beat freeze would plateau far more than three samples
        prev = col;
    }
}

// User 2026-12-16 "첫 음은 정확히 음표 위에 있는데 가면 갈수록 틀어짐 · 음표 바로 앞에 위치시키고": at the moment a
// note starts the line stands just before that note, whatever the note values of the bar (the line used to cross
// the bar at one speed, and engraved spacing is not proportional to time).
TEST_CASE("routine score strip: the playhead stands just before each note as the note starts")
{
    Fixture f;
    Result<routine::RhythmPage> page =
        routine::parseRhythmPage("title: Uneven\n1: h e e q | s s s s q h | q. e h | w\n", "test");
    REQUIRE(page);
    f.session.setModule("07");
    f.session.setPhrase(routine::PhraseKind::Rhythm, routine::rhythmPageLick(std::move(*page)));
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.setFreeHeight(true);
    strip.resize(stripWidth, 300);
    strip.show();
    QTest::qWait(80);
    ScoreView &view = *strip.view();
    const model::Score &score = view.score();
    REQUIRE(score.measures.size() == 4);
    const QColor playhead = f.theme.color(theme::Token::PlayheadColor);
    const auto columnOf = [&playhead](const QImage &img) {
        for (int x = 0; x < img.width(); ++x) {
            int hits = 0;
            for (int y = 0; y < img.height(); ++y) {
                const QColor p = img.pixelColor(x, y);
                const bool near = std::abs(p.red() - playhead.red()) <= 64
                    && std::abs(p.green() - playhead.green()) <= 64 && std::abs(p.blue() - playhead.blue()) <= 64;
                hits += near ? 1 : 0;
            }
            if (hits > 20) {
                return x;
            }
        }
        return -1;
    };
    int checked = 0;
    for (std::size_t m = 0; m < score.measures.size(); ++m) {
        for (const model::Beat &beat : score.measures[m].beats) {
            const std::optional<QRectF> note = view.rectFor("ns-" + beat.notes.front().id);
            REQUIRE(note.has_value());
            strip.setPlayheadTick(score.measureStartTick(m) + beat.tick);
            QTest::qWait(3);
            const int column = columnOf(view.grab().toImage());
            INFO("bar " << m << " tick " << beat.tick << " note at " << note->left() << " line at " << column);
            REQUIRE(column >= 0);
            REQUIRE(column < note->left()); // before the note, not on it
            REQUIRE(column > note->left() - 9.0); // and right before it
            ++checked;
        }
    }
    REQUIRE(checked == 14); // 4 + 6 + 3 + 1 notes, every one of them
}

TEST_CASE("routine score: each chord name stands on a band in its function's colour, bar by bar")
{
    // User 2026-12-15 (option 2): the chord-name row as a lane of colour, the notes untouched.
    Fixture f;
    RoutineScoreStrip strip(f.theme, f.settings, f.session, f.paths.verovioDir());
    strip.resize(stripWidth, 200);
    strip.show();
    QTest::qWait(60);
    ScoreView &view = *strip.view();
    const model::Score &score = view.score();
    std::vector<ChordBand> bands = view.chordBands();
    REQUIRE(bands.size() == 8); // C circle of fifths: one chord a bar
    std::ranges::sort(bands, {}, [](const ChordBand &band) {
        return band.rect.left();
    });
    const QColor tonic = f.theme.color(theme::Token::ChordTonicColor);
    const QColor nonTonic = f.theme.color(theme::Token::ChordNontonicColor);
    const std::array<QColor, 8> expected{tonic, nonTonic, nonTonic, tonic, tonic, nonTonic, nonTonic, tonic};
    for (std::size_t i = 0; i < bands.size(); ++i) {
        const QRectF name = view.rectFor("h-" + score.measures[i].chords.front().id).value_or(QRectF());
        const QRectF bar = view.rectFor("m-" + score.measures[i].id).value_or(QRectF());
        INFO("bar " << i);
        REQUIRE(bands[i].color == expected[i]);
        REQUIRE(bands[i].rect.contains(name)); // the name on its band
        REQUIRE(bands[i].rect.left() == bar.left()); // from the bar line ...
        REQUIRE(bands[i].rect.right() < bar.right()); // ... to just short of the next
        REQUIRE(bands[i].rect.right() > bar.right() - 4.0);
        REQUIRE(bands[i].rect.top() == bands[0].rect.top()); // one lane
        REQUIRE(bands[i].rect.height() == bands[0].rect.height());
        REQUIRE(bands[i].rect.bottom() < bar.center().y()); // above the notes
    }
    // painted under the ink: a point of the band away from the letters is neither paper nor ink
    const QImage image = view.grab().toImage();
    const QPoint inBand(static_cast<int>(bands[1].rect.right()) - 6, static_cast<int>(bands[1].rect.center().y()));
    const QPoint belowBand(inBand.x(), static_cast<int>(bands[1].rect.bottom()) + 4);
    REQUIRE(image.pixelColor(inBand) != image.pixelColor(belowBand));
    REQUIRE(image.pixelColor(inBand).blue() > image.pixelColor(inBand).red()); // sky blue on the paper
    const QDir shots(QCoreApplication::applicationDirPath() + QStringLiteral("/shots"));
    REQUIRE(shots.mkpath(QStringLiteral(".")));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-bands.png"))));

    // a small legend under the score names the functions on the line (user 2026-12-15)
    REQUIRE_FALSE(strip.legend()->isHidden());
    REQUIRE(strip.legend()->entries().size() == 2);
    REQUIRE(strip.legend()->entries()[0].name == QStringLiteral("토닉"));
    REQUIRE(strip.legend()->entries()[1].name == QStringLiteral("논토닉"));
    REQUIRE(strip.legend()->height() <= 24); // small
    // 보기 › 코드 역할 표시 끔: no bands, no legend, the strip as tall as before them
    const int withLegend = strip.wantedHeight();
    f.settings.setValue(setting::Key::ViewScoreChordColors, nlohmann::json(false));
    REQUIRE(view.chordBands().empty());
    REQUIRE(strip.legend()->isHidden());
    REQUIRE(strip.wantedHeight() == withLegend - strip.legend()->sizeHint().height());
    f.settings.setValue(setting::Key::ViewScoreChordColors, nlohmann::json(true));
    REQUIRE(view.chordBands().size() == 8);
    REQUIRE(strip.wantedHeight() == withLegend);

    // the secondary dominants take their own colour
    f.session.setMode("secondary-dominant");
    QTest::qWait(60);
    bands = view.chordBands();
    REQUIRE(bands.size() == 8);
    const QColor secondary = f.theme.color(theme::Token::ChordSecondaryColor);
    REQUIRE(std::ranges::count(bands, secondary, &ChordBand::color) == 5); // C7 B7 E7 A7 D7
    REQUIRE(strip.legend()->entries().size() == 3);
    REQUIRE(strip.legend()->entries()[2].name == QStringLiteral("세컨더리 도미넌트"));
    REQUIRE(strip.grab().save(shots.filePath(QStringLiteral("routine-score-bands-secondary.png"))));

    // a scale is not a chord: no band
    f.session.setModule("01");
    QTest::qWait(60);
    REQUIRE(view.chordBands().empty());
    REQUIRE(strip.legend()->isHidden());
}
