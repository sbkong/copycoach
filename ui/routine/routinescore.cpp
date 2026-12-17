// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/routinescore.h"

#include "core/routine/sequencer.h"
#include "core/score/meiwriter.h"
#include "generated/settingkeys.h"
#include "ui/routine/chordballoon.h"
#include "ui/routine/chordlegend.h"
#include "ui/routine/pickbar.h"
#include "ui/routine/routinesession.h"
#include "ui/score/scoredocument.h"
#include "ui/score/scoreview.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QEvent>
#include <QMouseEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace cc::ui
{

namespace
{

constexpr int emptyHeightPx = 60; // before the first score (a module without slots)
constexpr int freeMinHeightPx = 96; // a pane can be dragged down to about one staff
// TAB at 75 % of Verovio's size and without rhythm stems, like Guitar Pro's plain TAB (user 2026-12-03 "타브
// 글자를 줄이면" · "콩나물 없애자"): the TAB row then stands about as tall as the notation row.
// The engraving size is the copy view's default (scale 40) and never changes with the window: a size that
// followed the width (40..57, 2026-12-02 morning) read as the score growing and shrinking on its own (user
// 2026-12-02 "제멋대로"). 40 is the largest that keeps eight bars on one system at the 1280 px minimum window.

constexpr int tabScalePercent = 75;

} // namespace

RoutineScoreStrip::RoutineScoreStrip(const Theme &theme,
                                     Settings &settings,
                                     RoutineSession &session,
                                     const std::filesystem::path &verovioResources,
                                     QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_session(&session)
    , m_view(new ScoreView(theme, verovioResources, this))
    , m_legend(new ChordLegend(theme, this))
    , m_pickBar(new PickBar(theme, session, this))
{
    setAccessibleName(tr("루틴 악보"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_pickBar); // above the music, like the sample screen (rhythm.md section 22)
    layout->addWidget(m_view, 1);
    layout->addWidget(m_legend);
    m_legend->hide();
    m_view->setStripMode(true);
    m_view->setAccessibleName(tr("루틴 악보")); // the copy workspace's view keeps "악보"
    m_view->document().setOneSystem(true);
    connect(m_view, &ScoreView::laidOut, this, &RoutineScoreStrip::fitHeight);
    wireClicks();
    connect(m_session, &RoutineSession::pickedPatternsChanged, this, &RoutineScoreStrip::showPicked);
    connect(m_session, &RoutineSession::slotsChanged, this, &RoutineScoreStrip::rebuild);
    connect(m_session, &RoutineSession::playbackStyleChanged, this, [this](routine::PlaybackStyle) {
        rebuild();
    });
    connect(m_session, &RoutineSession::selectionChanged, this, [this](int) {
        showPosition();
    });
    connect(m_settings, &Settings::valueChanged, this, [this](setting::Key key) {
        if (key == setting::Key::ViewRoutineStaff) {
            rebuild();
        } else if (key == setting::Key::ViewScoreChordColors) {
            colorChords();
            fitHeight();
        }
    });
    connect(m_theme, &Theme::changed, this, &RoutineScoreStrip::colorChords); // the other theme's tones
    m_view->viewport()->setMouseTracking(true); // the balloon follows the pointer without a button held
    m_view->viewport()->installEventFilter(this);
    rebuild();
}

/// A click on a note or beside one moves the line there; on a page of rhythm patterns a click on a pattern's
/// number picks it instead (Shift: every pattern through to it), rhythm.md section 19.
void RoutineScoreStrip::wireClicks()
{
    connect(m_view, &ScoreView::beatClicked, this, [this](std::size_t measure, model::Tick tick) {
        m_session->setSelectedSlot(m_session->slotOfMeasure(static_cast<int>(measure)));
        // playing or not, the line goes to that note (user 2026-12-06): to where it is heard, when it is swung
        emit seekRequested(routine::soundingTick(m_view->score(), tick));
    });
    connect(m_view, &ScoreView::measureClicked, this, [this](std::size_t measure) {
        m_session->setSelectedSlot(m_session->slotOfMeasure(static_cast<int>(measure)));
        emit seekRequested(m_view->score().measureStartTick(measure));
    });
    connect(m_view, &ScoreView::sectionClicked, this, [this](std::size_t section, bool extend) {
        m_session->pickSection(section, extend);
    });
    // a block of beats dragged on the score is what is played, like in Guitar Pro (user 2026-12-16)
    connect(m_view, &ScoreView::selectionChanged, this, [this] {
        m_session->setPlayBlock(m_view->selectedTicks());
    });
}

bool RoutineScoreStrip::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view->viewport()) {
        if (event->type() == QEvent::MouseMove) {
            hoverAt(dynamic_cast<const QMouseEvent *>(event)->position().toPoint());
        } else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide) {
            hideBalloon();
        }
    }
    return QWidget::eventFilter(watched, event);
}

/// The chord symbol under the point is "h-<chord id>" (meiwriter); its measure's slot is what the balloon shows,
/// with the next slot named like the board's old head row.
void RoutineScoreStrip::hoverAt(QPoint viewportPoint)
{
    // a lick's slots are bars of a phrase, not voicings: its chord names have nothing for the balloon to show
    const bool chords = m_view->hasScore() && !m_session->onPhrase();
    const std::string id = chords ? m_view->elementAt(viewportPoint, QStringLiteral("harm")) : "";
    const int slot = id.empty() ? -1 : slotOfChord(id);
    const std::optional<QRectF> box = slot < 0 ? std::nullopt : m_view->rectFor(id);
    if (!box) {
        hideBalloon();
        return;
    }
    if (m_balloon == nullptr) {
        m_balloon = new ChordBalloon(*m_theme, *m_settings, window());
    }
    const std::vector<Slot> &slotList = m_session->slotList();
    const Slot &shown = slotList[static_cast<std::size_t>(slot)];
    const bool hasNext = slotList.size() > 1 && !shown.isScaleRun;
    const Slot *next =
        hasNext ? &slotList[static_cast<std::size_t>((slot + 1) % static_cast<int>(slotList.size()))] : nullptr;
    const QPoint anchor =
        m_view->viewport()->mapTo(window(), QPoint(static_cast<int>(box->center().x()), static_cast<int>(box->top())));
    m_balloon->showSlot(shown, next, m_session->tuning(), anchor);
}

void RoutineScoreStrip::hideBalloon()
{
    if (m_balloon != nullptr) {
        m_balloon->hide();
    }
}

const ChordBalloon *RoutineScoreStrip::balloon() const
{
    return m_balloon;
}

int RoutineScoreStrip::slotOfChord(const std::string &elementId) const
{
    const model::Score &score = m_view->score();
    for (std::size_t m = 0; m < score.measures.size(); ++m) {
        const bool here = std::ranges::any_of(score.measures[m].chords, [&](const model::ChordSymbol &chord) {
            return elementId == "h-" + chord.id;
        });
        if (here) {
            return m_session->slotOfMeasure(static_cast<int>(m));
        }
    }
    return -1;
}

void RoutineScoreStrip::setPlayheadTick(std::optional<model::Tick> tick)
{
    // the engine says when; the line stands where that moment is written (a swung eighth sounds late)
    m_playhead = tick ? std::optional(routine::writtenTick(m_view->score(), *tick)) : std::nullopt;
    showPosition();
}

ScoreView *RoutineScoreStrip::view() const
{
    return m_view;
}

bool RoutineScoreStrip::tabShown() const
{
    return m_settings->stringValue(setting::Key::ViewRoutineStaff) == QStringLiteral("tab");
}

/// The engine's score again (RoutineSession::buildScore carries the chord symbols), on the staff the setting
/// names; the strip then takes the engraved height.
void RoutineScoreStrip::rebuild()
{
    hideBalloon(); // the slot it described may be gone
    const model::Score score = m_session->buildScore();
    if (score.measures.empty()) {
        m_view->clear();
        m_view->setChordColors({});
        m_legend->hide();
        wantHeight(emptyHeightPx);
        return;
    }
    // notation, TAB, or both staves as a system (view.routine-staff "both", user 2026-12-11)
    const QString staff = m_settings->stringValue(setting::Key::ViewRoutineStaff);
    const bool tab = staff == QStringLiteral("tab");
    // a routine pattern is one line whatever the width; a lick is a phrase of any length and wraps like a page; a
    // page of rhythm patterns breaks where its patterns start, each one a line under its number
    const bool oneSystem = !m_session->onLick();
    m_view->document().setOneSystem(oneSystem);
    m_view->setMeiOptions(score::MeiOptions{.tabOnly = tab,
                                            .notationOnly = !tab && staff != QStringLiteral("both"),
                                            .tempoMark = false,
                                            .oneSystem = oneSystem,
                                            .breakAtSections = m_session->onRhythm(),
                                            .sectionLetters = !m_session->onRhythm(), // no numbers (2026-12-16)
                                            .signaturesOnFirstSystemOnly = true, // user 2026-12-17
                                            .tabScalePercent = tabScalePercent,
                                            .tabRhythm = false});
    m_view->setScore(score);
    m_view->setSelectedTicks(std::nullopt); // a block belongs to the score it was dragged on
    m_view->setSectionPicking(m_session->onRhythm());
    showPicked();
    colorChords();
    fitHeight();
    showPosition();
}

/// The picked patterns as the view knows them: sections, by id.
void RoutineScoreStrip::showPicked()
{
    std::set<std::string> ids;
    const std::vector<std::string> picked = m_session->pickedOnPage(); // none while the picked are shown together
    for (const model::Section &section : m_view->score().sections) {
        if (m_session->onRhythm() && std::ranges::find(picked, section.letter) != picked.end()) {
            ids.insert(section.id);
        }
    }
    m_view->setPickedSections(std::move(ids));
}

/// Behind each chord name its function's colour (user 2026-12-15), where the routine knows the function: the
/// shell and triad modules, whose slots are chords. A scale, a picking pattern or a lick has no chord to name it,
/// and a lick's own chord symbols may lie outside the key, where the rule says nothing.
void RoutineScoreStrip::colorChords()
{
    ChordColors colors;
    std::set<theme::Token> used;
    const std::vector<Slot> &slotList = m_session->slotList();
    const model::Score &score = m_view->score();
    const bool on =
        m_settings->boolValue(setting::Key::ViewScoreChordColors); // 보기 › 코드 역할 표시 (user 2026-12-15)
    for (std::size_t m = 0; on && m < score.measures.size(); ++m) {
        const int slot = m_session->slotOfMeasure(static_cast<int>(m));
        if (slot < 0 || slotList[static_cast<std::size_t>(slot)].isScaleRun) {
            continue;
        }
        const theme::Token token = slotList[static_cast<std::size_t>(slot)].chordColor;
        for (const model::ChordSymbol &chord : score.measures[m].chords) {
            colors[chord.id] = m_theme->color(token);
            used.insert(token);
        }
    }
    m_view->setChordColors(std::move(colors));
    showLegend(used);
}

/// The legend names the functions the line of music shows, in a fixed order; nothing to name, no legend.
void RoutineScoreStrip::showLegend(const std::set<theme::Token> &used)
{
    const std::array<ChordLegend::Entry, 3> all{
        ChordLegend::Entry{theme::Token::ChordTonicColor, tr("토닉")},
        ChordLegend::Entry{theme::Token::ChordNontonicColor, tr("논토닉")},
        ChordLegend::Entry{theme::Token::ChordSecondaryColor, tr("세컨더리 도미넌트")}};
    std::vector<ChordLegend::Entry> entries;
    for (const ChordLegend::Entry &entry : all) {
        if (used.contains(entry.color)) {
            entries.push_back(entry);
        }
    }
    m_legend->setVisible(!entries.empty());
    m_legend->setEntries(std::move(entries));
}

PickBar *RoutineScoreStrip::pickBar() const
{
    return m_pickBar;
}

const ChordLegend *RoutineScoreStrip::legend() const
{
    return m_legend;
}

/// Stopped: the line at the start of the selected slot's first bar (no fill on the bar, user 2026-11-29).
void RoutineScoreStrip::showPosition()
{
    if (!m_view->hasScore()) {
        return;
    }
    if (m_playhead) {
        m_view->setPlayheadTick(m_playhead);
        return;
    }
    const int slot = m_session->selectedSlot();
    if (slot < 0) {
        m_view->setPlayheadTick(std::nullopt);
        return;
    }
    const auto measure = static_cast<std::size_t>(m_session->measureOfSlot(slot));
    m_view->setPlayheadTick(m_view->score().measureStartTick(measure));
}

/// One strip, no scrolling: as tall as the engraved pages (one system normally; a narrow window wraps).
void RoutineScoreStrip::fitHeight()
{
    if (!m_view->hasScore()) {
        return;
    }
    const int gap = m_theme->spacing(theme::Spacing::ContentArea);
    double height = gap;
    ScoreDocument &document = m_view->document();
    for (int page = 0; page < document.pageCount(); ++page) {
        height += (document.page(page).sizePx.height() * m_view->zoom()) + gap;
    }
    const int legend = m_legend->isHidden() ? 0 : m_legend->sizeHint().height();
    const int bar = m_pickBar->isHidden() ? 0 : m_pickBar->sizeHint().height();
    wantHeight(static_cast<int>(std::ceil(height)) + legend + bar);
}

void RoutineScoreStrip::wantHeight(int height)
{
    if (!m_free) {
        setFixedHeight(height);
    }
    if (height == m_wanted) {
        return;
    }
    m_wanted = height;
    updateGeometry();
    emit heightWanted(height);
}

void RoutineScoreStrip::setFreeHeight(bool on)
{
    m_free = on;
    setMinimumHeight(on ? freeMinHeightPx : m_wanted);
    setMaximumHeight(on ? QWIDGETSIZE_MAX : m_wanted);
    m_view->setVerticalScrollBarPolicy(on ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
}

int RoutineScoreStrip::wantedHeight() const
{
    return m_wanted;
}

QSize RoutineScoreStrip::sizeHint() const
{
    return {QWidget::sizeHint().width(), m_wanted};
}

} // namespace cc::ui
